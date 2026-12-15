package main

import (
	"crypto/rand"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"os"
	"path/filepath"
	"sync"
	"time"

	bolt "go.etcd.io/bbolt"
)

type problem string

func (e problem) Error() string { return string(e) }

const (
	badInput         problem = "INPUT"
	invalidUsername  problem = "USERNAME"
	invalidPassword  problem = "PASSWORD"
	badCredentials   problem = "CREDENTIALS"
	unauthorized     problem = "SESSION"
	nameTaken        problem = "TAKEN"
	busy             problem = "BUSY"
	invalidDeck      problem = "DECK"
	missingCards     problem = "NOT_OWNED"
	conflict         problem = "REVISION"
	deckLimit        problem = "LIMIT"
	lastDeck         problem = "LAST_DECK"
	insufficientGold problem = "GOLD"
)

// Old accounts and their card IDs stay together in the original buckets.
const schema = "hearthstonelike:v2:"

var (
	players  = []byte(schema + "players")
	accounts = []byte(schema + "accounts")
	sessions = []byte(schema + "sessions")
	orders   = []byte(schema + "orders")
	results  = []byte(schema + "results")
	history  = []byte(schema + "history")
)

type service struct {
	db *bolt.DB
	*catalogue
	exchange string
	hashing  chan struct{}
	importMu sync.Mutex
}

func openService(config, file, exchange string) (*service, error) {
	c, err := loadCatalogue(config)
	if err != nil {
		return nil, err
	}
	for _, dir := range []string{filepath.Dir(file), filepath.Join(exchange, "tickets"), filepath.Join(exchange, "results")} {
		if err := os.MkdirAll(dir, 0700); err != nil {
			return nil, err
		}
	}
	db, err := bolt.Open(file, 0600, &bolt.Options{Timeout: time.Second})
	if err != nil {
		return nil, err
	}
	err = db.Update(func(tx *bolt.Tx) error {
		for _, name := range [][]byte{players, accounts, sessions, orders, results, history} {
			if _, err := tx.CreateBucketIfNotExists(name); err != nil {
				return err
			}
		}
		return nil
	})
	if err != nil {
		db.Close()
		return nil, err
	}
	return &service{db: db, catalogue: c, exchange: exchange, hashing: make(chan struct{}, 4)}, nil
}

func randomID() string {
	var buf [32]byte
	rand.Read(buf[:])
	return hex.EncodeToString(buf[:])
}

func digest(token string) []byte {
	h := sha256.Sum256([]byte(token))
	return h[:]
}

func put(b *bolt.Bucket, key []byte, value any) error {
	data, err := json.Marshal(value)
	if err != nil {
		return err
	}
	return b.Put(key, data)
}

func (s *service) health() error {
	return s.db.View(func(*bolt.Tx) error { return nil })
}

type snapshot struct {
	player
	Prices map[int]int `json:"prices"`
}

// Authenticate, apply the mutation and persist its snapshot in the same transaction.
func (s *service) profile(token string, change func(*bolt.Tx, *player) error) (snapshot, error) {
	var out snapshot
	run := s.db.View
	if change != nil {
		run = s.db.Update
	}
	err := run(func(tx *bolt.Tx) error {
		p, err := current(tx, token)
		if err != nil {
			return err
		}
		if change != nil {
			if err := change(tx, &p); err != nil {
				return err
			}
			if err := put(tx.Bucket(players), []byte(p.ID), p); err != nil {
				return err
			}
		}
		out = snapshot{p, s.prices}
		return nil
	})
	return out, err
}
