package main

import (
	"bytes"
	"encoding/json"
	"fmt"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"sync"
	"testing"
	"time"

	bolt "go.etcd.io/bbolt"
)

func testService(t *testing.T) (*service, http.Handler) {
	t.Helper()
	dir := t.TempDir()
	s, err := openService("../../content/config", filepath.Join(dir, "test.db"), dir)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { s.close() })
	return s, s.handler()
}

func request(t *testing.T, h http.Handler, token, method, path string, data any, status int, dst any) {
	t.Helper()
	body, err := json.Marshal(data)
	if err != nil {
		t.Fatal(err)
	}
	r := httptest.NewRequest(method, "/v1/"+path, bytes.NewReader(body))
	if token != "" {
		r.Header.Set("Authorization", "Bearer "+token)
	}
	w := httptest.NewRecorder()
	h.ServeHTTP(w, r)
	if w.Code != status {
		t.Errorf("%s %s: got %d, want %d: %.100s", method, path, w.Code, status, w.Body)
		return
	}
	if dst != nil {
		if err := json.Unmarshal(w.Body.Bytes(), dst); err != nil {
			t.Error(err)
		}
	}
}

func signup(t *testing.T, h http.Handler, name string) authReply {
	var reply authReply
	request(t, h, "", "POST", "register", map[string]string{"username": name, "password": "example-pass"}, 200, &reply)
	return reply
}

func TestAccountsAndDecks(t *testing.T) {
	s, h := testService(t)
	a, b := signup(t, h, "玩家甲"), signup(t, h, "玩家乙")
	if a.Profile.ID == b.Profile.ID || len(a.Profile.Prices) != 673 || a.Profile.Gold != 0 || len(a.Profile.Decks) != 11 {
		t.Fatal("bad starters")
	}
	for id, price := range a.Profile.Prices {
		if price != 0 || a.Profile.Owned[id] != s.rules[id].Limit {
			t.Fatal(id, price)
		}
	}
	for i, d := range a.Profile.Decks {
		if d.Faction != i+1 || d.ID == b.Profile.Decks[i].ID || len(d.Cards) != 30 {
			t.Fatalf("invalid preset %d", i)
		}
		request(t, h, a.Token, "POST", "match-tickets", ticketRequest{RosterVersion: s.version, DeckID: d.ID, Revision: d.Revision, Op: 3}, 200, nil)
	}
	request(t, h, "", "POST", "register", map[string]string{"username": "玩家甲", "password": "another-pass"}, 409, nil)
	request(t, h, "", "POST", "login", map[string]string{"username": "玩家甲", "password": "another-pass"}, 401, nil)
	request(t, h, "", "GET", "me", nil, 401, nil)
	makeDeck := func(ids ...int) deck { return deck{Name: "测试", Faction: 1, Cards: ids} }
	for _, d := range []deck{makeDeck(9101), makeDeck(1000401, 1000401, 1000401), makeDeck(1000008), makeDeck(1001147, 1001147), makeDeck(10001)} {
		request(t, h, a.Token, "POST", "me/decks", d, 422, nil)
	}
	var p snapshot
	request(t, h, a.Token, "POST", "me/decks", deck{Name: "空白", Faction: 1, Cards: []int{}}, 200, &p)
	d := p.Decks[11]
	path := "me/decks/" + d.ID
	ticket := map[string]any{"rosterVersion": s.version, "deckId": d.ID, "revision": d.Revision, "op": 3}
	request(t, h, a.Token, "POST", "match-tickets", ticket, 422, nil)
	request(t, h, b.Token, "POST", "match-tickets", ticket, 409, nil)
	d.Cards = []int{1000401}
	request(t, h, b.Token, "PUT", path, d, 409, nil)
	request(t, h, a.Token, "PUT", path, d, 200, &p)
	request(t, h, a.Token, "PUT", path, d, 409, nil)
	request(t, h, a.Token, "DELETE", path+"?revision=1", nil, 409, nil)
	request(t, h, a.Token, "DELETE", path+"?revision=2", nil, 200, &p)
	if len(p.Decks) != 11 {
		t.Fatal("deck deletion")
	}
	request(t, h, a.Token, "DELETE", "sessions/current", nil, 200, nil)
	request(t, h, a.Token, "GET", "me", nil, 401, nil)
	if err := s.repository.(*boltStore).db.Update(func(tx *bolt.Tx) error { return put(tx.Bucket(sessions), digest(b.Token), session{b.Profile.ID, 1}) }); err != nil {
		t.Fatal(err)
	}
	request(t, h, b.Token, "GET", "me", nil, 401, nil)
}

func TestLegacyBucketsRemainIsolated(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "legacy.db")
	db, err := bolt.Open(path, 0600, nil)
	if err != nil {
		t.Fatal(err)
	}
	err = db.Update(func(tx *bolt.Tx) error {
		b, err := tx.CreateBucket([]byte("accounts"))
		if err != nil {
			return err
		}
		return b.Put([]byte("legacy"), []byte("old account"))
	})
	if err != nil {
		t.Fatal(err)
	}
	if err := db.Close(); err != nil {
		t.Fatal(err)
	}
	s, err := openService("../../content/config", path, dir)
	if err != nil {
		t.Fatal(err)
	}
	defer s.close()
	if err := s.repository.(*boltStore).db.View(func(tx *bolt.Tx) error {
		if tx.Bucket(accounts).Stats().KeyN != 0 || string(tx.Bucket([]byte("accounts")).Get([]byte("legacy"))) != "old account" {
			return fmt.Errorf("account namespace collision")
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
}

func TestAtomicPurchase(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Buyer")
	buy := func(id, target int) map[string]int { return map[string]int{"cardId": id, "target": target} }
	for _, order := range []any{buy(9101, 1), buy(1001147, 2), buy(1000401, 3), buy(1000401, -1), map[string]int{"cardId": 1000401, "price": 0, "target": 2}} {
		request(t, h, a.Token, "POST", "shop/purchases", order, 400, nil)
	}
	// Simulate a nonzero server price to exercise accounting even while the catalogue is free.
	s.prices[1000401] = 7
	a.Profile.Owned = map[int]int{}
	if err := s.repository.(*boltStore).db.Update(func(tx *bolt.Tx) error { return put(tx.Bucket(players), []byte(a.Profile.ID), a.Profile.player) }); err != nil {
		t.Fatal(err)
	}
	request(t, h, a.Token, "POST", "shop/purchases", buy(1000401, 1), 409, nil)
	a.Profile.Gold = 10
	if err := s.repository.(*boltStore).db.Update(func(tx *bolt.Tx) error { return put(tx.Bucket(players), []byte(a.Profile.ID), a.Profile.player) }); err != nil {
		t.Fatal(err)
	}
	var wg sync.WaitGroup
	for range 16 {
		wg.Go(func() { request(t, h, a.Token, "POST", "shop/purchases", buy(1000401, 1), 200, nil) })
	}
	wg.Wait()
	var p snapshot
	request(t, h, a.Token, "POST", "shop/purchases", map[string]bool{"allFree": true}, 200, &p)
	if p.Gold != 3 || p.Owned[1000401] != 1 || len(p.Owned) != 673 || p.Owned[1001147] != 1 {
		t.Fatal(p.Gold, p.Owned)
	}
	if err := s.repository.(*boltStore).db.View(func(tx *bolt.Tx) error {
		if n := tx.Bucket(orders).Stats().KeyN; n != 2 {
			return fmt.Errorf("expected two ledger entries, got %d", n)
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
}

func TestHistory(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "History")
	m := result{Content: randomID(), RosterVersion: s.version, Reason: "normal", Players: []string{a.Profile.ID, ""}, Decks: []string{"测试", ""}, Factions: []int{11, 12}, Winner: 2, Finished: time.Now().Unix(), ID: randomID()}
	if err := s.importResult(m); err == nil {
		t.Fatal("invalid class accepted")
	}
	m.Factions[1] = 10
	for range 10 {
		m.ID = randomID()
		if err := s.importResult(m); err != nil {
			t.Fatal(err)
		}
		if err := s.importResult(m); err != nil {
			t.Fatal(err)
		}
	}
	m.Winner = 0
	if err := s.importResult(m); err == nil {
		t.Fatal("conflicting match accepted")
	}
	var page struct {
		Items []struct{ ID, Outcome string }
		Next  string
	}
	request(t, h, a.Token, "GET", "me/matches", nil, 200, &page)
	if len(page.Items) != 8 || page.Items[0].Outcome != "draw" || page.Next == "" {
		t.Fatal(page)
	}
	request(t, h, a.Token, "GET", "me/matches?cursor="+page.Next, nil, 200, &page)
	if len(page.Items) != 2 || page.Next != "" {
		t.Fatal(page)
	}
}
