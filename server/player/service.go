package main

import (
	"crypto/rand"
	"crypto/sha256"
	"encoding/hex"
	"os"
	"path/filepath"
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
	rosterMismatch   problem = "ROSTER_MISMATCH"
	deckLimit        problem = "LIMIT"
	lastDeck         problem = "LAST_DECK"
	insufficientGold problem = "GOLD"
)

// Each operation owns its transaction. A failed edit publishes neither the
// player nor a ledger entry. Readers get an isolated, authenticated snapshot.
type repository interface {
	lookup(key string) (account, bool, error)
	issue(key string, a account, created *player, token string, expires int64) (player, error)
	logout(token string) error
	expireSessions() error
	transactProfile(token string, change profileEdit) (player, error)
	commitResult(result) error
	matches(token, cursor string) (matchPage, error)
	health() error
	close() error
}

type profileDraft struct {
	player
	order *order
}

type profileEdit func(*profileDraft) error

type service struct {
	repository
	*catalogue
	exchange string
	hashing  chan struct{}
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
	store, err := openBoltStore(file)
	if err != nil {
		return nil, err
	}
	return &service{repository: store, catalogue: c, exchange: exchange, hashing: make(chan struct{}, 4)}, nil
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

type snapshot struct {
	player
	RosterVersion string      `json:"rosterVersion"`
	Prices        map[int]int `json:"prices"`
}

func (s *service) profile(token string, change profileEdit) (snapshot, error) {
	p, err := s.transactProfile(token, change)
	if err != nil {
		return snapshot{}, err
	}
	return snapshot{p, s.version, s.prices}, nil
}
