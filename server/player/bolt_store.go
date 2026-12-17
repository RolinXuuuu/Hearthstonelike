package main

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"time"

	bolt "go.etcd.io/bbolt"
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

type boltStore struct{ db *bolt.DB }

func openBoltStore(file string) (*boltStore, error) {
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
	return &boltStore{db}, nil
}
func (s *boltStore) close() error { return s.db.Close() }

func put(b *bolt.Bucket, key []byte, value any) error {
	if b == nil {
		return errors.New("missing storage bucket")
	}
	data, err := json.Marshal(value)
	if err != nil {
		return err
	}
	return b.Put(key, data)
}

func (s *boltStore) health() error {
	return s.db.View(func(*bolt.Tx) error { return nil })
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

func (s *boltStore) lookup(key string) (account, bool, error) {
	var a account
	var found bool
	err := s.db.View(func(tx *bolt.Tx) error {
		data := tx.Bucket(accounts).Get([]byte(key))
		if data == nil {
			return nil
		}
		found = true
		return json.Unmarshal(data, &a)
	})
	return a, found, err
}

// Registration, player creation and session publication are a single commit.
func (s *boltStore) issue(key string, a account, created *player, token string, expires int64) (player, error) {
	var p player
	err := s.db.Update(func(tx *bolt.Tx) error {
		if created != nil {
			if tx.Bucket(accounts).Get([]byte(key)) != nil {
				return nameTaken
			}
			p = *created
			if err := put(tx.Bucket(accounts), []byte(key), a); err != nil {
				return err
			}
			if err := put(tx.Bucket(players), []byte(p.ID), p); err != nil {
				return err
			}
		} else if err := json.Unmarshal(tx.Bucket(players).Get([]byte(a.PlayerID)), &p); err != nil {
			return err
		}
		return put(tx.Bucket(sessions), digest(token), session{p.ID, expires})
	})
	return p, err
}

func (s *boltStore) logout(token string) error {
	return s.db.Update(func(tx *bolt.Tx) error {
		if _, err := current(tx, token); err != nil {
			return err
		}
		return tx.Bucket(sessions).Delete(digest(token))
	})
}

func (s *boltStore) expireSessions() error {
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

func (s *boltStore) transactProfile(token string, change profileEdit) (player, error) {
	run := s.db.View
	if change != nil {
		run = s.db.Update
	}
	var out player
	err := run(func(tx *bolt.Tx) error {
		p, err := current(tx, token)
		if err != nil {
			return err
		}
		if change == nil {
			out = p
			return nil
		}
		draft := profileDraft{player: p}
		if err := change(&draft); err != nil {
			return err
		}
		if err := put(tx.Bucket(players), []byte(p.ID), draft.player); err != nil {
			return err
		}
		if draft.order != nil {
			if err := put(tx.Bucket(orders), []byte(randomID()), draft.order); err != nil {
				return err
			}
		}
		out = draft.player
		return nil
	})
	if err != nil {
		return player{}, err
	}
	return out, nil
}

// Persist the immutable result and both players' history indexes atomically.
func (s *boltStore) commitResult(m result) error {
	return s.db.Update(func(tx *bolt.Tx) error {
		matches := tx.Bucket(results)
		id := []byte(m.ID)
		data, err := json.Marshal(m)
		if err != nil {
			return err
		}
		if prev := matches.Get(id); prev != nil {
			if !bytes.Equal(prev, data) {
				return resultConflict
			}
			return nil
		}
		var names [2]string
		for i, pid := range m.Players {
			if pid == "" {
				continue
			}
			var p player
			raw := tx.Bucket(players).Get([]byte(pid))
			if raw == nil {
				return fmt.Errorf("%w: unknown player", invalidResult)
			}
			if err := json.Unmarshal(raw, &p); err != nil {
				return err
			}
			names[i] = p.Username
		}
		for side, pid := range m.Players {
			if pid == "" {
				continue
			}
			b, err := tx.Bucket(history).CreateBucketIfNotExists([]byte(pid))
			if err != nil {
				return err
			}
			key := []byte(fmt.Sprintf("%020d-%s", m.Finished, m.ID))
			err = put(b, key, m.row(side, names[1-side]))
			if err != nil {
				return err
			}
		}
		return matches.Put(id, data)
	})
}

func (s *boltStore) matches(token, cursor string) (matchPage, error) {
	// Authorization and pagination observe the same read transaction.
	page := matchPage{Items: []json.RawMessage{}}
	err := s.db.View(func(tx *bolt.Tx) error {
		profile, err := current(tx, token)
		if err != nil {
			return err
		}
		b := tx.Bucket(history).Bucket([]byte(profile.ID))
		if b == nil {
			return nil
		}
		c := b.Cursor()
		k, v := c.Last()
		if cursor != "" {
			k, v = c.Seek([]byte(cursor))
			if string(k) != cursor {
				return badInput
			}
		}
		for ; k != nil; k, v = c.Prev() {
			if len(page.Items) == 8 {
				page.Next = string(k)
				break
			}
			page.Items = append(page.Items, bytes.Clone(v))
		}
		return nil
	})
	return page, err
}
