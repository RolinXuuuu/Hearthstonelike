package main

import (
	"encoding/json"
	"net/http/httptest"
	"strings"
	"testing"
)

func TestInvalidCommandsDoNotMutateProfile(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Buyer")
	const order = `{"cardId":10005,"target":1}`
	for _, test := range []struct{ method, path, body string }{
		{"POST", "/v1/shop/purchases", order + ` {}`},
		{"POST", "/v1/shop/purchases", order + strings.Repeat(" ", 8192)},
		{"POST", "/v1/shop/purchases", `{"cardId":10005,"target":1,"price":0}`},
		{"DELETE", "/v1/sessions/current", strings.Repeat("x", 8193)},
	} {
		r := httptest.NewRequest(test.method, test.path, strings.NewReader(test.body))
		r.Header.Set("Authorization", "Bearer "+a.Token)
		w := httptest.NewRecorder()
		h.ServeHTTP(w, r)
		var response struct{ Error string }
		if w.Code != 400 || json.Unmarshal(w.Body.Bytes(), &response) != nil || response.Error != "INPUT" {
			t.Fatalf("%s: %d %.100s", test.path, w.Code, w.Body)
		}
	}
	profile, err := s.profile(a.Token, nil)
	if err != nil || profile.Owned[10005] != 0 {
		t.Fatal("invalid request changed the session or inventory", err)
	}
}

func TestDeckRevisionUsesStoredSnapshot(t *testing.T) {
	s, h := testService(t)
	a := signup(t, h, "Builder")
	d := a.Profile.Decks[0]
	d.Name = "updated"
	p, err := s.saveDeck(a.Token, d.ID, d)
	if err != nil || p.Decks[0].Revision != d.Revision+1 {
		t.Fatal("revision not advanced", err)
	}
	if _, err := s.ticket(a.Token, ticketRequest{RosterVersion: s.version, DeckID: d.ID, Revision: d.Revision, Op: 3}); err != conflict {
		t.Fatal("expected stale ticket rejection", err)
	}
	var response struct{ Error string }
	request(t, h, a.Token, "PUT", "me/decks/"+d.ID, d, 409, &response)
	if response.Error != "REVISION" {
		t.Fatal("unexpected conflict code", response.Error)
	}
}
