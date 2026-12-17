package main

import (
	"encoding/json"
	"errors"
	"io"
	"log"
	"net/http"
	"strconv"
	"strings"
)

func (p problem) status() int {
	switch p {
	case badInput, invalidUsername, invalidPassword:
		return http.StatusBadRequest
	case unauthorized, badCredentials:
		return http.StatusUnauthorized
	case nameTaken, conflict, rosterMismatch, insufficientGold, lastDeck, deckLimit:
		return http.StatusConflict
	case invalidDeck, missingCards:
		return http.StatusUnprocessableEntity
	case busy:
		return http.StatusTooManyRequests
	default:
		return http.StatusInternalServerError
	}
}

func bearer(r *http.Request) string {
	token, ok := strings.CutPrefix(r.Header.Get("Authorization"), "Bearer ")
	if !ok {
		return ""
	}
	return token
}

type endpoint func(*http.Request) (any, error)

// Decode the entire command before the service opens a transaction.
func withJSON[T any](fn func(*http.Request, T) (any, error)) endpoint {
	return func(r *http.Request) (any, error) {
		var in T
		d := json.NewDecoder(r.Body)
		d.DisallowUnknownFields()
		if d.Decode(&in) != nil || d.Decode(new(any)) != io.EOF {
			return nil, badInput
		}
		return fn(r, in)
	}
}

func (s *service) handler() http.Handler {
	mux := http.NewServeMux()
	bind := func(pattern string, fn endpoint) {
		mux.HandleFunc(pattern, func(w http.ResponseWriter, r *http.Request) {
			w.Header().Set("Content-Type", "application/json; charset=utf-8")
			w.Header().Set("Cache-Control", "no-store")
			r.Body = http.MaxBytesReader(w, r.Body, 8192)
			var out any
			var err error
			if r.Method == http.MethodGet || r.Method == http.MethodHead || r.Method == http.MethodDelete {
				_, err = io.Copy(io.Discard, r.Body)
			}
			if err != nil {
				err = badInput
			} else {
				out, err = fn(r)
			}
			if err != nil {
				var p problem
				if !errors.As(err, &p) {
					log.Printf("%s: %v", pattern, err)
					p = "STORAGE"
				}
				w.WriteHeader(p.status())
				out = map[string]problem{"error": p}
			}
			json.NewEncoder(w).Encode(out)
		})
	}
	bind("GET /healthz", func(*http.Request) (any, error) {
		return "ember_player", s.health()
	})
	bind("POST /v1/register", withJSON(func(_ *http.Request, in credentials) (any, error) {
		return s.authenticate(in, true)
	}))
	bind("POST /v1/login", withJSON(func(_ *http.Request, in credentials) (any, error) {
		return s.authenticate(in, false)
	}))
	bind("DELETE /v1/sessions/current", func(r *http.Request) (any, error) {
		return struct{}{}, s.logout(bearer(r))
	})
	bind("GET /v1/me", func(r *http.Request) (any, error) {
		return s.profile(bearer(r), nil)
	})
	bind("POST /v1/shop/purchases", withJSON(func(r *http.Request, in purchaseRequest) (any, error) {
		return s.purchase(bearer(r), in)
	}))
	saveDeck := withJSON(func(r *http.Request, d deck) (any, error) {
		return s.saveDeck(bearer(r), r.PathValue("id"), d)
	})
	bind("POST /v1/me/decks", saveDeck)
	bind("PUT /v1/me/decks/{id}", saveDeck)
	bind("DELETE /v1/me/decks/{id}", func(r *http.Request) (any, error) {
		revision, err := strconv.Atoi(r.URL.Query().Get("revision"))
		if err != nil {
			return nil, conflict
		}
		return s.deleteDeck(bearer(r), r.PathValue("id"), revision)
	})
	bind("POST /v1/match-tickets", withJSON(func(r *http.Request, in ticketRequest) (any, error) {
		ticket, err := s.ticket(bearer(r), in)
		return map[string]string{"ticket": ticket}, err
	}))
	bind("GET /v1/me/matches", func(r *http.Request) (any, error) {
		return s.matches(bearer(r), r.URL.Query().Get("cursor"))
	})
	return mux
}
