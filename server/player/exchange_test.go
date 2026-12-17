package main

import (
	"context"
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestTicketRequiresMatchingRoster(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "BuilderA")
	d := a.Profile.Decks[0]
	if a.Profile.RosterVersion != s.version || len(s.version) != 64 {
		t.Fatal("missing roster digest")
	}
	for _, version := range []string{"", "old"} {
		_, err := s.ticket(a.Token, ticketRequest{DeckID: d.ID, Revision: d.Revision, Op: 1, RosterVersion: version})
		if err != rosterMismatch {
			t.Fatal("stale roster accepted", err)
		}
	}
	entries, err := os.ReadDir(filepath.Join(s.exchange, "tickets"))
	if err != nil || len(entries) != 0 {
		t.Fatal("stale roster wrote ticket", err)
	}
}

func TestHistoryReadDoesNotImportOtherPlayers(t *testing.T) {
	s, h := testService(t)
	reader := signup(t, h, "Reader")
	player := signup(t, h, "Winner")
	pending := filepath.Join(s.exchange, "results")
	m := result{Content: randomID(), RosterVersion: s.version, Reason: "normal", Players: []string{player.Profile.ID, ""}, Decks: []string{"test", ""}, Factions: []int{11, 10}, Winner: 0, Finished: time.Now().Unix()}
	for range 1000 {
		m.ID = randomID()
		data, err := json.Marshal(m)
		if err != nil {
			t.Fatal(err)
		}
		if err = os.WriteFile(filepath.Join(pending, m.ID+".json"), data, 0600); err != nil {
			t.Fatal(err)
		}
	}
	start := time.Now()
	page, err := s.matches(reader.Token, "")
	t.Log("query with 1000 pending results", time.Since(start))
	if err != nil || len(page.Items) != 0 {
		t.Fatal(page, err)
	}
	files, err := os.ReadDir(pending)
	if err != nil || len(files) != 1000 {
		t.Fatal("request processed queued results", len(files), err)
	}
	own, err := s.matches(player.Token, "")
	if err != nil || len(own.Items) != 0 {
		t.Fatal("matched before import", err)
	}
	retries := make(map[string]retry)
	cancelled, cancel := context.WithCancel(t.Context())
	cancel()
	s.drain(cancelled, retries)
	if files, _ := os.ReadDir(pending); len(files) != 1000 {
		t.Fatal("ignored shutdown")
	}
	s.drain(t.Context(), retries)
	if files, _ := os.ReadDir(pending); len(files) != 0 || len(retries) != 0 {
		t.Fatal("undelivered batch", len(files), len(retries))
	}
	n := 0
	for cursor := ""; ; {
		page, err := s.matches(player.Token, cursor)
		if err != nil {
			t.Fatal(err)
		}
		n += len(page.Items)
		if page.Next == "" {
			break
		}
		cursor = page.Next
	}
	if n != 1000 {
		t.Fatal("history incomplete after import", n)
	}
}

func TestDeliveryAcknowledgementAndQuarantine(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Alice")
	b := signup(t, h, "Bobby")
	m := result{Content: randomID(), RosterVersion: s.version, Reason: "normal", ID: randomID(), Players: []string{a.Profile.ID, b.Profile.ID}, Decks: []string{"test", "test"}, Factions: []int{1, 2}, Winner: 0, Finished: time.Now().Unix()}
	pending := filepath.Join(s.exchange, "results", m.ID+".json")
	receipt := filepath.Join(s.exchange, "receipts", m.ID+".json")
	deliver := func(data []byte) {
		t.Helper()
		if err := os.WriteFile(pending, data, 0600); err != nil {
			t.Fatal(err)
		}
		s.drain(t.Context(), make(map[string]retry))
		if _, err := os.Stat(pending); !os.IsNotExist(err) {
			t.Fatal("unprocessed delivery", err)
		}
	}
	data, _ := json.Marshal(m)
	for range 2 {
		deliver(data)
		ack, err := os.ReadFile(receipt)
		if err != nil || string(ack) != string(data) {
			t.Fatal("missing receipt", err)
		}
		if err = os.Remove(receipt); err != nil {
			t.Fatal(err)
		}
	}
	m.Winner = 1
	conflict, _ := json.Marshal(m)
	deliver(conflict)
	deliver([]byte("{"))
	m.ID = randomID()
	m.Winner = 5
	invalid, _ := json.Marshal(m)
	deliver(invalid)
	files, err := os.ReadDir(filepath.Join(s.exchange, "quarantine"))
	if err != nil || len(files) != 3 {
		t.Fatal("expected three quarantined results", err)
	}
	for _, token := range []string{a.Token, b.Token} {
		page, err := s.matches(token, "")
		if err != nil || len(page.Items) != 1 {
			t.Fatal("duplicate history", err)
		}
		var row struct{ Outcome string }
		if err = json.Unmarshal(page.Items[0], &row); err != nil || (row.Outcome == "win") != (token == a.Token) {
			t.Fatal("result overwritten", err)
		}
	}
}

func TestLostReceiptRetriesAlreadyCommittedMatch(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Receipt")
	m := result{ID: randomID(), Content: randomID(), RosterVersion: randomID(), Reason: "normal", Players: []string{a.Profile.ID, ""}, Decks: []string{"test", ""}, Factions: []int{1, 2}, Winner: 0, Finished: time.Now().Unix()}
	path := filepath.Join(s.exchange, "results", m.ID+".json")
	data, _ := json.Marshal(m)
	if err := os.WriteFile(path, data, 0600); err != nil {
		t.Fatal(err)
	}
	receipts := filepath.Join(s.exchange, "receipts")
	if err := os.WriteFile(receipts, []byte{0}, 0600); err != nil {
		t.Fatal(err)
	}
	retries := make(map[string]retry)
	s.drain(t.Context(), retries)
	if len(retries) != 1 {
		t.Fatal("missing retry")
	}
	if err := os.Remove(receipts); err != nil {
		t.Fatal(err)
	}
	// The transaction succeeded. A retry only republishes the acknowledgement.
	for range 2 {
		page, err := s.matches(a.Token, "")
		if err != nil || len(page.Items) != 1 {
			t.Fatal("bad replay", err)
		}
		if _, waiting := retries[filepath.Base(path)]; waiting {
			retries[filepath.Base(path)] = retry{}
		}
		s.drain(t.Context(), retries)
	}
	if _, err := os.Stat(filepath.Join(receipts, filepath.Base(path))); err != nil {
		t.Fatal(err)
	}
	if len(retries) != 0 {
		t.Fatal("receipt still pending")
	}
}

func TestMissingWinnerCannotCreateVictory(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "InvalidWin")
	m := map[string]any{"id": randomID(), "content": randomID(), "rosterVersion": s.version, "players": []string{a.Profile.ID, ""}, "decks": []string{"test", ""}, "factions": []int{1, 2}, "turns": 3, "finished": time.Now().Unix(), "reason": "normal"}
	data, _ := json.Marshal(m)
	path := filepath.Join(s.exchange, "results", "missing.json")
	if err := os.WriteFile(path, data, 0600); err != nil {
		t.Fatal(err)
	}
	s.drain(t.Context(), make(map[string]retry))
	page, err := s.matches(a.Token, "")
	if err != nil || len(page.Items) != 0 {
		t.Fatal("malformed result awarded a win", err)
	}
}
