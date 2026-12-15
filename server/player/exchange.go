package main

import (
	"encoding/hex"
	"encoding/json"
	"log"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"time"

	bolt "go.etcd.io/bbolt"
)

var roomCode = regexp.MustCompile(`^[0-9]{6}$`)

type ticketRequest struct {
	DeckID, Room string
	Revision, Op int
}

func (s *service) ticket(sessionToken string, in ticketRequest) (string, error) {
	// Opening operations in game.proto: CREATE=1, JOIN=2, BOT=3.
	if in.Op < 1 || in.Op > 3 || (in.Op == 2 && !roomCode.MatchString(in.Room)) || (in.Op != 2 && in.Room != "") {
		return "", badInput
	}
	var d deck
	var playerID string
	err := s.db.View(func(tx *bolt.Tx) error {
		p, err := current(tx, sessionToken)
		if err != nil {
			return err
		}
		i := p.index(in.DeckID)
		if i < 0 || p.Decks[i].Revision != in.Revision {
			return conflict
		}
		d, playerID = p.Decks[i], p.ID
		return s.validate(d, p.Owned, true)
	})
	if err != nil {
		return "", err
	}
	token := randomID()
	data, err := json.Marshal(map[string]any{
		"player": playerID, "op": in.Op, "room": in.Room, "deck": d, "expires": time.Now().Add(time.Minute).Unix(),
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
	ID       string   `json:"id"`
	Players  []string `json:"players"`
	Decks    []string `json:"decks"`
	Factions []int    `json:"factions"`
	Winner   int      `json:"winner"`
	Turns    int      `json:"turns"`
	Reason   string   `json:"reason"`
	Finished int64    `json:"finished"`
}

// A crash after commit but before unlink simply replays the same match ID.
func (s *service) drain() {
	s.importMu.Lock()
	defer s.importMu.Unlock()
	dir := filepath.Join(s.exchange, "results")
	files, err := os.ReadDir(dir)
	if err != nil {
		log.Print(err)
		return
	}
	for _, f := range files {
		if f.IsDir() || !strings.HasSuffix(f.Name(), ".json") {
			continue
		}
		path := filepath.Join(dir, f.Name())
		var m result
		err := readJSON(path, &m)
		if err == nil {
			err = s.importResult(m)
		}
		if err == nil {
			err = os.Remove(path)
		}
		if err != nil {
			log.Printf("pending result %s: %v", f.Name(), err)
		}
	}
}
