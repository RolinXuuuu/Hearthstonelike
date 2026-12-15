package main

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"unicode"
	"unicode/utf8"
)

const copies = 2

type deck struct {
	ID       string `json:"id"`
	Revision int    `json:"revision"`
	Name     string `json:"name"`
	Faction  int    `json:"faction"`
	Cards    []int  `json:"cards"`
}

type catalogue struct {
	factions map[int]int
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
	var rows []struct{ ID, Faction int }
	var rules struct{ Presets [][]int }
	if err := readJSON(filepath.Join(dir, "cards.json"), &rows); err != nil {
		return nil, err
	}
	if err := readJSON(filepath.Join(dir, "rules.json"), &rules); err != nil {
		return nil, err
	}
	c := &catalogue{factions: map[int]int{}, prices: map[int]int{}}
	// Only collectible rows from the workbook are for sale. Powers and tokens live in rules.extras.
	for _, row := range rows {
		if _, exists := c.factions[row.ID]; exists || row.ID < 10001 || row.Faction < 0 || row.Faction > 2 {
			return nil, fmt.Errorf("bad card %d", row.ID)
		}
		c.factions[row.ID], c.prices[row.ID] = row.Faction, 0
	}
	names := []string{"逐日之火", "深潮回响"}
	if len(rules.Presets) != len(names) {
		return nil, fmt.Errorf("expected two presets")
	}
	for i, ids := range rules.Presets {
		d := deck{Name: names[i], Faction: i + 1, Revision: 1}
		for _, id := range ids {
			d.Cards = append(d.Cards, id, id)
		}
		c.starters = append(c.starters, d)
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
	for _, d := range c.starters {
		d.ID = randomID()
		p.Decks = append(p.Decks, d)
		for _, id := range d.Cards {
			p.Owned[id] = copies
		}
	}
	return p
}

func (c *catalogue) validate(d deck, owned map[int]int, play bool) error {
	if strings.TrimSpace(d.Name) == "" || utf8.RuneCountInString(d.Name) > 12 || strings.IndexFunc(d.Name, unicode.IsControl) >= 0 ||
		(d.Faction != 1 && d.Faction != 2) || d.Cards == nil || len(d.Cards) > 30 || (play && len(d.Cards) != 30) {
		return invalidDeck
	}
	used := map[int]int{}
	for _, id := range d.Cards {
		f, exists := c.factions[id]
		used[id]++
		if !exists || (f != 0 && f != d.Faction) || used[id] > copies {
			return invalidDeck
		}
		if used[id] > owned[id] {
			return missingCards
		}
	}
	return nil
}
