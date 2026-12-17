package main

import (
	"context"
	"encoding/hex"
	"encoding/json"
	"errors"
	"io"
	"log"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"time"
)

var roomCode = regexp.MustCompile(`^[0-9]{6}$`)

type ticketRequest struct {
	DeckID, Room, RosterVersion string
	Revision, Op                int
}

func (s *service) ticket(sessionToken string, in ticketRequest) (string, error) {
	// Opening operations in game.proto: CREATE=1, JOIN=2, BOT=3.
	if in.Op < 1 || in.Op > 3 || (in.Op == 2 && !roomCode.MatchString(in.Room)) || (in.Op != 2 && in.Room != "") {
		return "", badInput
	}
	p, err := s.transactProfile(sessionToken, nil)
	if err != nil {
		return "", err
	}
	if in.RosterVersion != s.version {
		return "", rosterMismatch
	}
	i := p.index(in.DeckID)
	if i < 0 || p.Decks[i].Revision != in.Revision {
		return "", conflict
	}
	d := p.Decks[i]
	if err := s.validate(d, p.Owned, true); err != nil {
		return "", err
	}
	token := randomID()
	data, err := json.Marshal(map[string]any{
		"rosterVersion": s.version, "player": p.ID, "op": in.Op, "room": in.Room, "deck": d, "expires": time.Now().Add(time.Minute).Unix(),
	})
	if err != nil {
		return "", err
	}
	// Return the bearer only after the snapshot is complete. The game consumes it by atomic rename.
	path := filepath.Join(s.exchange, "tickets", hex.EncodeToString(digest(token))+".json")
	if err := os.WriteFile(path, data, 0600); err != nil {
		return "", err
	}
	return token, nil
}

func (s *service) expireTickets() {
	dir := filepath.Join(s.exchange, "tickets")
	files, err := os.ReadDir(dir)
	if err != nil {
		log.Print(err)
		return
	}
	for _, f := range files {
		if f.IsDir() || !(strings.HasSuffix(f.Name(), ".json") || strings.HasSuffix(f.Name(), ".used")) {
			continue
		}
		if info, err := f.Info(); err == nil && time.Since(info.ModTime()) > 2*time.Minute {
			os.Remove(filepath.Join(dir, f.Name()))
		}
	}
}

type result struct {
	Content       string   `json:"content"`
	RosterVersion string   `json:"rosterVersion"`
	ID            string   `json:"id"`
	Players       []string `json:"players"`
	Decks         []string `json:"decks"`
	Factions      []int    `json:"factions"`
	Winner        int      `json:"winner"`
	Turns         int      `json:"turns"`
	Reason        string   `json:"reason"`
	Finished      int64    `json:"finished"`
}

// Only the background importer owns results/. A crash after commit but before
// acknowledgement replays the same ID and the same payload in the next pass.
func (s *service) consume(path string) error {
	data, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	m := result{Winner: -1, Turns: -1} // omitted fields must never imply a win for seat zero
	if err = json.Unmarshal(data, &m); err == nil {
		err = s.importResult(m)
		if err != nil && !errors.Is(err, invalidResult) && !errors.Is(err, resultConflict) {
			return err // transient store error; keep the original delivery
		}
	}
	if err != nil {
		dir := filepath.Join(s.exchange, "quarantine")
		if createErr := os.MkdirAll(dir, 0700); createErr != nil {
			return createErr
		}
		// A permanent rejection describes these exact bytes only. A corrected
		// delivery with the same ID must still reach the transaction.
		name := filepath.Base(path) + "." + hex.EncodeToString(digest(string(data)))
		if moveErr := os.Rename(path, filepath.Join(dir, name)); moveErr != nil {
			return moveErr
		}
		log.Printf("quarantined delivery %s: %v", name, err)
		return nil
	}
	// A duplicate under an auxiliary name must not forge the canonical receipt.
	if filepath.Base(path) != m.ID+".json" {
		return os.Remove(path)
	}
	receipts := filepath.Join(s.exchange, "receipts")
	if err = os.MkdirAll(receipts, 0700); err != nil {
		return err
	}
	// Atomic handoff of the exact bytes, only after the storage transaction commits.
	return os.Rename(path, filepath.Join(receipts, filepath.Base(path)))
}

type retry struct {
	due   time.Time
	delay time.Duration
}

// The importer owns its own retry state. Reads of a player's history never
// touch this directory, even while the service catches up after a restart.
func (s *service) drain(ctx context.Context, retries map[string]retry) {
	dir := filepath.Join(s.exchange, "results")
	handle, err := os.Open(dir)
	if err != nil {
		log.Print(err)
		return
	}
	defer handle.Close()
	for ctx.Err() == nil {
		files, err := handle.ReadDir(64)
		if err == io.EOF {
			return
		}
		if err != nil {
			log.Print(err)
			return
		}
		for _, f := range files {
			if ctx.Err() != nil {
				return
			}
			if !f.Type().IsRegular() || !strings.HasSuffix(f.Name(), ".json") {
				continue
			}
			name := f.Name()
			attempt := retries[name]
			if time.Now().Before(attempt.due) {
				continue
			}
			path := filepath.Join(dir, name)
			if err := s.consume(path); err != nil {
				if _, statErr := os.Stat(path); os.IsNotExist(statErr) {
					delete(retries, name)
					continue
				}
				attempt.delay = min(time.Minute, max(time.Second, 2*attempt.delay))
				attempt.due = time.Now().Add(attempt.delay)
				retries[name] = attempt
				log.Printf("pending result %s, retry in %s: %v", name, attempt.delay, err)
			} else {
				delete(retries, name)
			}
		}
	}
}
