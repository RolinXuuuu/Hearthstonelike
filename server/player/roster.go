package main

import (
	"bytes"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"os"
	"slices"
)

type cardRule struct {
	ID       int
	ClassIDs []int `json:"classIds"`
	Limit    int
	Runes    []int
}

type classDef struct {
	ID     int
	Preset string
	Deck   []int
	Power  struct{ ID int }
}

type roster struct {
	version string
	heroes  map[int]classDef
	rules   map[int]cardRule
}

func readRoster(path string) (*roster, error) {
	var src struct {
		Classes []classDef
		Cards   []cardRule
	}
	data, err := os.ReadFile(path)
	if err != nil {
		return nil, err
	}
	data = bytes.ReplaceAll(data, []byte("\r\n"), []byte("\n"))
	if err := json.Unmarshal(data, &src); err != nil {
		return nil, err
	}
	r := &roster{hex.EncodeToString(digest(string(data))), map[int]classDef{}, map[int]cardRule{}}
	powers := map[int]bool{}
	for _, h := range src.Classes {
		if _, exists := r.heroes[h.ID]; exists || h.ID < 1 || h.Power.ID <= 0 || powers[h.Power.ID] {
			return nil, fmt.Errorf("invalid class %d", h.ID)
		}
		powers[h.Power.ID] = true
		r.heroes[h.ID] = h
	}
	if len(r.heroes) == 0 {
		return nil, fmt.Errorf("empty roster")
	}
	for _, c := range src.Cards {
		if _, exists := r.rules[c.ID]; exists || c.ID < 1 || powers[c.ID] || len(c.ClassIDs) == 0 || c.Limit < 1 || c.Limit > 2 || len(c.Runes) != 3 {
			return nil, fmt.Errorf("invalid card %d", c.ID)
		}
		for _, id := range c.ClassIDs {
			if _, ok := r.heroes[id]; !ok && (id != 0 || len(c.ClassIDs) != 1) {
				return nil, fmt.Errorf("invalid class on %d", c.ID)
			}
		}
		for _, n := range c.Runes {
			if n < 0 || n > 3 {
				return nil, fmt.Errorf("invalid rune on %d", c.ID)
			}
		}
		r.rules[c.ID] = c
	}
	for _, h := range r.heroes {
		if !r.valid(h.ID, h.Deck, true) {
			return nil, fmt.Errorf("invalid starter %d", h.ID)
		}
	}
	return r, nil
}

func (r *roster) valid(hero int, cards []int, complete bool) bool {
	if _, ok := r.heroes[hero]; !ok || cards == nil || len(cards) > 30 || complete && len(cards) != 30 {
		return false
	}
	var runes [3]int
	used := map[int]int{}
	for _, id := range cards {
		c, ok := r.rules[id]
		used[id]++
		if !ok || used[id] > c.Limit || !slices.Contains(c.ClassIDs, 0) && !slices.Contains(c.ClassIDs, hero) {
			return false
		}
		for i, n := range c.Runes {
			runes[i] = max(runes[i], n)
		}
	}
	return runes[0]+runes[1]+runes[2] <= 3
}
