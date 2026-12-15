package main

import (
	"crypto/pbkdf2"
	"crypto/sha256"
	"crypto/subtle"
	"encoding/json"
	"regexp"
	"strings"
	"time"
	"unicode/utf8"

	bolt "go.etcd.io/bbolt"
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

func current(tx *bolt.Tx, token string) (player, error) {
	var p player
	if len(token) != 64 {
		return p, unauthorized
	}
	var login session
	if json.Unmarshal(tx.Bucket(sessions).Get(digest(token)), &login) != nil || login.Expires <= time.Now().Unix() {
		return p, unauthorized
	}
	err := json.Unmarshal(tx.Bucket(players).Get([]byte(login.PlayerID)), &p)
	return p, err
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
	key := []byte(strings.ToLower(in.Username))
	a := account{Salt: randomID()}
	if !register {
		err := s.db.View(func(tx *bolt.Tx) error {
			data := tx.Bucket(accounts).Get(key)
			if data == nil {
				return nil
			}
			return json.Unmarshal(data, &a)
		})
		if err != nil {
			return nil, err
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
	var p player
	err = s.db.Update(func(tx *bolt.Tx) error {
		if register {
			if tx.Bucket(accounts).Get(key) != nil {
				return nameTaken
			}
			p = s.newPlayer(in.Username)
			a.PlayerID, a.Hash = p.ID, hash
			if err := put(tx.Bucket(accounts), key, a); err != nil {
				return err
			}
			if err := put(tx.Bucket(players), []byte(p.ID), p); err != nil {
				return err
			}
		} else if err := json.Unmarshal(tx.Bucket(players).Get([]byte(a.PlayerID)), &p); err != nil {
			return err
		}
		return put(tx.Bucket(sessions), digest(token), session{p.ID, time.Now().Add(7 * 24 * time.Hour).Unix()})
	})
	if err != nil {
		return nil, err
	}
	return &authReply{token, snapshot{p, s.prices}}, nil
}

func (s *service) logout(token string) error {
	return s.db.Update(func(tx *bolt.Tx) error {
		if _, err := current(tx, token); err != nil {
			return err
		}
		return tx.Bucket(sessions).Delete(digest(token))
	})
}

func (s *service) expireSessions() error {
	return s.db.Update(func(tx *bolt.Tx) error {
		c := tx.Bucket(sessions).Cursor()
		now := time.Now().Unix()
		for k, v := c.First(); k != nil; k, v = c.Next() {
			var login session
			if json.Unmarshal(v, &login) != nil || login.Expires <= now {
				if err := c.Delete(); err != nil {
					return err
				}
			}
		}
		return nil
	})
}
