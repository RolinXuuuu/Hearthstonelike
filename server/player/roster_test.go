package main

import "testing"

func TestDraftAndMatchUseTheSameCollection(t *testing.T) {
	c, err := loadCatalogue("../../content/config")
	if err != nil {
		t.Fatal(err)
	}
	p := c.newPlayer("draft")
	d := p.Decks[0]
	if c.validate(d, p.Owned, false) != nil || c.validate(d, p.Owned, true) != nil {
		t.Fatal("complete deck must be usable for both saving and matches")
	}
	delete(p.Owned, d.Cards[0])
	if c.validate(d, p.Owned, false) != missingCards || c.validate(d, p.Owned, true) != missingCards {
		t.Fatal("both operations require owned cards")
	}
	p = c.newPlayer("draft")
	d.Cards = d.Cards[:29]
	if c.validate(d, p.Owned, false) != nil || c.validate(d, p.Owned, true) != invalidDeck {
		t.Fatal("incomplete decks can only be saved")
	}
}

func TestSharedConstructionContract(t *testing.T) {
	r, err := readRoster("../../content/config/roster.json")
	if err != nil {
		t.Fatal(err)
	}
	if len(r.rules) != 673 || len(r.heroes) != 11 {
		t.Fatal("roster size")
	}
	for id, h := range r.heroes {
		if !r.valid(id, h.Deck, true) || r.valid(id, h.Deck[:29], true) || !r.valid(id, h.Deck[:29], false) || r.valid(id, append(h.Deck, 1001372), false) {
			t.Errorf("invalid deck size checks for %d", id)
		}
	}
	var data struct {
		Fixtures []cardRule
		Cases    []struct {
			Name    string
			ClassID int
			Cards   []int
			Valid   bool
		}
	}
	if err := readJSON("../../tests/content/decks.json", &data); err != nil {
		t.Fatal(err)
	}
	for _, c := range data.Fixtures {
		r.rules[c.ID] = c
	}
	for _, c := range data.Cases {
		if got := r.valid(c.ClassID, c.Cards, false); got != c.Valid {
			t.Errorf("%s: got %t", c.Name, got)
		}
	}
}
