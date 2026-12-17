package main

import (
	"encoding/json"
	"fmt"
	"maps"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"unicode"
	"unicode/utf8"
)

type deck struct {
	ID       string `json:"id"`
	Revision int    `json:"revision"`
	Name     string `json:"name"`
	Faction  int    `json:"faction"`
	Cards    []int  `json:"cards"`
}

type catalogue struct {
	*roster
	prices   map[int]int
	starters []deck
}

func readJSON(path string, dst any) error {
	data, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	return json.Unmarshal(data, dst)
}

func loadCatalogue(dir string) (*catalogue, error) {
	r, err := readRoster(filepath.Join(dir, "roster.json"))
	if err != nil {
		return nil, err
	}
	var rows []struct {
		ID     int
		Script string
	}
	if err := readJSON(filepath.Join(dir, "cards.json"), &rows); err != nil {
		return nil, err
	}
	c := &catalogue{roster: r, prices: map[int]int{}}
	for _, row := range rows {
		_, known := r.rules[row.ID]
		if _, duplicate := c.prices[row.ID]; !known || duplicate || row.Script == "" {
			return nil, fmt.Errorf("invalid battle card %d", row.ID)
		}
		c.prices[row.ID] = 0
	}
	if len(c.prices) != len(r.rules) {
		return nil, fmt.Errorf("incomplete battle catalogue")
	}
	for _, id := range slices.Sorted(maps.Keys(r.heroes)) {
		h := r.heroes[id]
		c.starters = append(c.starters, deck{Name: h.Preset, Faction: id, Revision: 1, Cards: h.Deck})
	}
	starter := c.newPlayer("test")
	for _, d := range starter.Decks {
		if err := c.validate(d, starter.Owned, true); err != nil {
			return nil, fmt.Errorf("invalid preset %s: %w", d.Name, err)
		}
	}
	return c, nil
}

type player struct {
	ID       string      `json:"id"`
	Username string      `json:"username"`
	Gold     int         `json:"gold"`
	Owned    map[int]int `json:"owned"`
	Decks    []deck      `json:"decks"`
}

func (c *catalogue) newPlayer(name string) player {
	p := player{ID: randomID(), Username: name, Owned: map[int]int{}}
	for id, rule := range c.rules {
		p.Owned[id] = rule.Limit
	}
	for _, d := range c.starters {
		d.ID = randomID()
		d.Cards = slices.Clone(d.Cards)
		p.Decks = append(p.Decks, d)
	}
	return p
}

func (c *catalogue) validate(d deck, owned map[int]int, complete bool) error {
	if strings.TrimSpace(d.Name) == "" || utf8.RuneCountInString(d.Name) > 12 || strings.IndexFunc(d.Name, unicode.IsControl) >= 0 ||
		!c.valid(d.Faction, d.Cards, complete) {
		return invalidDeck
	}
	used := map[int]int{}
	for _, id := range d.Cards {
		used[id]++
		if used[id] > owned[id] {
			return missingCards
		}
	}
	return nil
}
