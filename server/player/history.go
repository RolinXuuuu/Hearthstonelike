package main

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"

	bolt "go.etcd.io/bbolt"
)

func (s *service) importResult(m result) error {
	if len(m.ID) != 64 || len(m.Players) != 2 || len(m.Factions) != 2 || len(m.Decks) != 2 ||
		m.Players[0] == "" || m.Players[0] == m.Players[1] || m.Winner < 0 || m.Winner > 2 || m.Finished <= 0 || m.Turns < 0 {
		return errors.New("invalid match")
	}
	for _, f := range m.Factions {
		if _, ok := s.heroes[f]; !ok {
			return errors.New("invalid faction")
		}
	}
	return s.db.Update(func(tx *bolt.Tx) error {
		matches := tx.Bucket(results)
		id := []byte(m.ID)
		data, err := json.Marshal(m)
		if err != nil {
			return err
		}
		if prev := matches.Get(id); prev != nil {
			if !bytes.Equal(prev, data) {
				return errors.New("conflicting match result")
			}
			return nil
		}
		var names [2]string
		for i, pid := range m.Players {
			if pid == "" {
				continue
			}
			var p player
			if err := json.Unmarshal(tx.Bucket(players).Get([]byte(pid)), &p); err != nil {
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
			outcome := "loss"
			if m.Winner == 2 {
				outcome = "draw"
			} else if m.Winner == side {
				outcome = "win"
			}
			key := []byte(fmt.Sprintf("%020d-%s", m.Finished, m.ID))
			err = put(b, key, map[string]any{
				"id": m.ID, "outcome": outcome, "opponent": names[1-side], "deck": m.Decks[side],
				"faction": m.Factions[side], "opponentFaction": m.Factions[1-side], "turns": m.Turns,
				"reason": m.Reason, "finished": m.Finished,
			})
			if err != nil {
				return err
			}
		}
		return matches.Put(id, data)
	})
}

type matchPage struct {
	Items []json.RawMessage `json:"items"`
	Next  string            `json:"next"`
}

func (s *service) matches(token, cursor string) (matchPage, error) {
	profile, err := s.profile(token, nil)
	if err != nil {
		return matchPage{}, err
	}
	s.drain()
	page := matchPage{Items: []json.RawMessage{}}
	err = s.db.View(func(tx *bolt.Tx) error {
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
