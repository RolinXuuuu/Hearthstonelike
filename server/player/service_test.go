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
	t.Cleanup(func() { s.db.Close() })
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
	if a.Profile.ID == b.Profile.ID || len(a.Profile.Prices) != 60 || a.Profile.Gold != 0 || len(a.Profile.Decks) != 2 {
		t.Fatal("bad starters")
	}
	for id, price := range a.Profile.Prices {
		if price != 0 || id < 10001 {
			t.Fatal(id, price)
		}
	}
	request(t, h, "", "POST", "register", map[string]string{"username": "玩家甲", "password": "another-pass"}, 409, nil)
	request(t, h, "", "POST", "login", map[string]string{"username": "玩家甲", "password": "another-pass"}, 401, nil)
	request(t, h, "", "GET", "me", nil, 401, nil)
	makeDeck := func(ids ...int) deck { return deck{Name: "测试", Faction: 1, Cards: ids} }
	for _, d := range []deck{makeDeck(9001), makeDeck(10001, 10001, 10001), makeDeck(10043), makeDeck(10005), makeDeck(99999)} {
		request(t, h, a.Token, "POST", "me/decks", d, 422, nil)
	}
	var p snapshot
	request(t, h, a.Token, "POST", "me/decks", deck{Name: "空白", Faction: 1, Cards: []int{}}, 200, &p)
	d := p.Decks[2]
	path := "me/decks/" + d.ID
	ticket := map[string]any{"deckId": d.ID, "revision": d.Revision, "op": 3}
	request(t, h, a.Token, "POST", "match-tickets", ticket, 422, nil)
	request(t, h, b.Token, "POST", "match-tickets", ticket, 409, nil)
	d.Cards = []int{10001}
	request(t, h, b.Token, "PUT", path, d, 409, nil)
	request(t, h, a.Token, "PUT", path, d, 200, &p)
	request(t, h, a.Token, "PUT", path, d, 409, nil)
	request(t, h, a.Token, "DELETE", path+"?revision=1", nil, 409, nil)
	request(t, h, a.Token, "DELETE", path+"?revision=2", nil, 200, &p)
	if len(p.Decks) != 2 {
		t.Fatal("deck deletion")
	}
	request(t, h, a.Token, "DELETE", "sessions/current", nil, 200, nil)
	request(t, h, a.Token, "GET", "me", nil, 401, nil)
	if err := s.db.Update(func(tx *bolt.Tx) error { return put(tx.Bucket(sessions), digest(b.Token), session{b.Profile.ID, 1}) }); err != nil {
		t.Fatal(err)
	}
	request(t, h, b.Token, "GET", "me", nil, 401, nil)
}

func TestAtomicPurchase(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Buyer")
	buy := func(id, target int) map[string]int { return map[string]int{"cardId": id, "target": target} }
	for _, order := range []any{buy(9001, 1), buy(10005, 3), buy(10005, -1), map[string]int{"cardId": 10005, "price": 0, "target": 2}} {
		request(t, h, a.Token, "POST", "shop/purchases", order, 400, nil)
	}
	// Simulate a nonzero server price to exercise accounting even while the catalogue is free.
	s.prices[10005] = 7
	request(t, h, a.Token, "POST", "shop/purchases", buy(10005, 1), 409, nil)
	a.Profile.Gold = 10
	if err := s.db.Update(func(tx *bolt.Tx) error { return put(tx.Bucket(players), []byte(a.Profile.ID), a.Profile.player) }); err != nil {
		t.Fatal(err)
	}
	var wg sync.WaitGroup
	for range 16 {
		wg.Go(func() { request(t, h, a.Token, "POST", "shop/purchases", buy(10005, 1), 200, nil) })
	}
	wg.Wait()
	var p snapshot
	request(t, h, a.Token, "POST", "shop/purchases", map[string]bool{"allFree": true}, 200, &p)
	if p.Gold != 3 || p.Owned[10005] != 1 || len(p.Owned) != 60 {
		t.Fatal(p.Gold, p.Owned)
	}
	if err := s.db.View(func(tx *bolt.Tx) error {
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
	m := result{Players: []string{a.Profile.ID, ""}, Decks: []string{"测试", ""}, Factions: []int{1, 2}, Winner: 2, Finished: time.Now().Unix()}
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
