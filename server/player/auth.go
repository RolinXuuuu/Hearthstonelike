package main

import (
	"crypto/pbkdf2"
	"crypto/sha256"
	"crypto/subtle"
	"regexp"
	"strings"
	"time"
	"unicode/utf8"
)

var username = regexp.MustCompile(`^[\p{L}\p{N}_-]{3,16}$`)

type account struct {
	PlayerID string
	Salt     string
	Hash     []byte
}

type session struct {
	PlayerID string
	Expires  int64
}

type credentials struct{ Username, Password string }

type authReply struct {
	Token   string   `json:"token"`
	Profile snapshot `json:"profile"`
}

func (s *service) authenticate(in credentials, register bool) (*authReply, error) {
	in.Username = strings.TrimSpace(in.Username)
	if !username.MatchString(in.Username) {
		return nil, invalidUsername
	}
	if n := utf8.RuneCountInString(in.Password); n < 8 || n > 128 || strings.TrimSpace(in.Password) == "" {
		return nil, invalidPassword
	}
	select {
	case s.hashing <- struct{}{}:
		defer func() { <-s.hashing }()
	default:
		return nil, busy
	}
	key := strings.ToLower(in.Username)
	a := account{Salt: randomID()}
	if !register {
		stored, found, err := s.lookup(key)
		if err != nil {
			return nil, err
		}
		if found {
			a = stored
		}
	}
	// Keep password derivation outside the write lock, including for unknown names.
	hash, err := pbkdf2.Key(sha256.New, in.Password, []byte(a.Salt), 600000, 32)
	if err != nil {
		return nil, err
	}
	if !register && subtle.ConstantTimeCompare(hash, a.Hash) != 1 {
		return nil, badCredentials
	}
	token := randomID()
	var created *player
	if register {
		p := s.newPlayer(in.Username)
		a.PlayerID, a.Hash = p.ID, hash
		created = &p
	}
	p, err := s.issue(key, a, created, token, time.Now().Add(7*24*time.Hour).Unix())
	if err != nil {
		return nil, err
	}
	return &authReply{token, snapshot{p, s.version, s.prices}}, nil
}
