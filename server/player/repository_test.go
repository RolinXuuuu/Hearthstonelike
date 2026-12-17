package main

import (
	"maps"
	"path/filepath"
	"reflect"
	"slices"
	"testing"

	bolt "go.etcd.io/bbolt"
)

// Only profile operations are needed to test the inventory business rules.
type profileMemory struct {
	repository
	saved  player
	ledger []order
}

func (m *profileMemory) transactProfile(token string, edit profileEdit) (player, error) {
	if token != "test" {
		return player{}, unauthorized
	}
	draft := profileDraft{player: m.saved}
	draft.Owned = maps.Clone(m.saved.Owned)
	draft.Decks = slices.Clone(m.saved.Decks)
	for i := range draft.Decks {
		draft.Decks[i].Cards = slices.Clone(draft.Decks[i].Cards)
	}
	if edit != nil {
		if err := edit(&draft); err != nil {
			return player{}, err
		}
		m.saved = draft.player
		if draft.order != nil {
			m.ledger = append(m.ledger, *draft.order)
		}
	}
	return draft.player, nil
}

func TestInventoryWithoutDatabase(t *testing.T) {
	c, err := loadCatalogue("../../content/config")
	if err != nil {
		t.Fatal(err)
	}
	m := &profileMemory{saved: c.newPlayer("Memory")}
	s := &service{repository: m, catalogue: c}
	const id = 1000401
	s.prices[id] = 6
	m.saved.Gold = 10
	delete(m.saved.Owned, id)
	if _, err = s.purchase("test", purchaseRequest{CardID: id, Target: 2}); err != insufficientGold {
		t.Fatal(err)
	}
	if len(m.ledger) != 0 || m.saved.Gold != 10 || m.saved.Owned[id] != 0 {
		t.Fatal("failed edit leaked")
	}
	for range 2 {
		if _, err = s.purchase("test", purchaseRequest{CardID: id, Target: 1}); err != nil {
			t.Fatal(err)
		}
	}
	if len(m.ledger) != 1 || m.ledger[0].GoldDelta != -6 || m.saved.Gold != 4 || m.saved.Owned[id] != 1 {
		t.Fatal("bad purchase")
	}
	if _, err = s.saveDeck("test", "", deck{Name: "Not owned", Faction: 1, Cards: []int{id, id}}); err != missingCards {
		t.Fatal(err)
	}
	m.saved.Decks = m.saved.Decks[:1]
	d := m.saved.Decks[0]
	if _, err = s.deleteDeck("test", d.ID, d.Revision); err != lastDeck {
		t.Fatal(err)
	}
}

func TestLedgerFailureRollsBackPlayer(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Rollback")
	const id = 1000401
	s.prices[id] = 7
	a.Profile.Gold = 12
	delete(a.Profile.Owned, id)
	// Lose the order bucket after loading the account. The ledger write fails
	// after the updated player has already been written in the same transaction.
	db := s.repository.(*boltStore).db
	if err := db.Update(func(tx *bolt.Tx) error {
		if err := put(tx.Bucket(players), []byte(a.Profile.ID), a.Profile.player); err != nil {
			return err
		}
		return tx.DeleteBucket(orders)
	}); err != nil {
		t.Fatal(err)
	}
	if got, err := s.purchase(a.Token, purchaseRequest{CardID: id, Target: 1}); err == nil || got.ID != "" {
		t.Fatal("failed purchase published")
	}
	p, err := s.profile(a.Token, nil)
	if err != nil || p.Gold != 12 || p.Owned[id] != 0 {
		t.Fatal("balance or cards leaked from aborted transaction", err)
	}
}

func TestConcurrentDeckRevisionsSurviveRestart(t *testing.T) {
	dir := t.TempDir()
	open := func() *service {
		s, err := openService("../../content/config", filepath.Join(dir, "players.db"), dir)
		if err != nil {
			t.Fatal(err)
		}
		return s
	}
	s := open()
	defer func() { s.close() }()
	h := s.handler()
	a := signup(t, h, "Concurrent")
	b := signup(t, h, "OtherAccount")
	d := a.Profile.Decks[0]
	start := make(chan struct{})
	done := make(chan error, 2)
	for _, name := range []string{"Edit A", "Edit B"} {
		go func() {
			candidate := d
			candidate.Name = name
			<-start
			_, err := s.saveDeck(a.Token, d.ID, candidate)
			done <- err
		}()
	}
	close(start)
	first, second := <-done, <-done
	if !(first == nil && second == conflict || first == conflict && second == nil) {
		t.Fatal(first, second)
	}
	p, err := s.saveDeck(a.Token, "", deck{Name: "Draft", Faction: 1, Cards: []int{}})
	if err != nil || p.Decks[0].Revision != d.Revision+1 {
		t.Fatal("stale revision", err)
	}
	draft := p.Decks[len(p.Decks)-1]
	if _, err = s.ticket(a.Token, ticketRequest{DeckID: draft.ID, Revision: draft.Revision, Op: 1, RosterVersion: s.version}); err != invalidDeck {
		t.Fatal("ticket for draft", err)
	}
	m := result{ID: randomID(), Content: randomID(), RosterVersion: s.version, Players: []string{p.ID, ""}, Decks: []string{"Preset", ""}, Factions: []int{1, 2}, Winner: 0, Reason: "normal", Finished: 1000}
	if err = s.importResult(m); err != nil {
		t.Fatal(err)
	}
	before, err := s.matches(a.Token, "")
	if err != nil || len(before.Items) != 1 {
		t.Fatal(err)
	}
	if err = s.close(); err != nil {
		t.Fatal(err)
	}
	s = open()
	loaded, err := s.profile(a.Token, nil)
	if err != nil || !reflect.DeepEqual(loaded, p) {
		t.Fatal("saved profile changed across restart", err)
	}
	page, err := s.matches(a.Token, "")
	if err != nil || !reflect.DeepEqual(before, page) {
		t.Fatal("history changed across restart", err)
	}
	other, err := s.matches(b.Token, "")
	if err != nil || len(other.Items) != 0 {
		t.Fatal("history leaked", err)
	}
}

func TestExpireAdjacentSessions(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Expiry")
	db := s.repository.(*boltStore).db
	if err := db.Update(func(tx *bolt.Tx) error {
		for range 100 {
			if err := put(tx.Bucket(sessions), digest(randomID()), session{a.Profile.ID, 1}); err != nil {
				return err
			}
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if err := s.expireSessions(); err != nil {
		t.Fatal(err)
	}
	if err := db.View(func(tx *bolt.Tx) error {
		if n := tx.Bucket(sessions).Stats().KeyN; n != 1 {
			t.Errorf("%d sessions remain, expected just one", n)
		}
		_, err := current(tx, a.Token)
		return err
	}); err != nil {
		t.Fatal(err)
	}
}
