package main

import (
	"encoding/json"
	"errors"
	"fmt"
	"regexp"
)

var (
	resultDigest   = regexp.MustCompile(`^[0-9a-f]{64}$`)
	invalidResult  = errors.New("invalid match")
	resultConflict = errors.New("conflicting match result")
)

func (s *service) importResult(m result) error {
	// The version identifies the rules used at the time of play. An older
	// version remains valid while its delivery is pending across a release.
	if !resultDigest.MatchString(m.ID) || !resultDigest.MatchString(m.Content) || !resultDigest.MatchString(m.RosterVersion) ||
		(m.Reason != "normal" && m.Reason != "concede" && m.Reason != "disconnect") ||
		len(m.Players) != 2 || len(m.Factions) != 2 || len(m.Decks) != 2 ||
		m.Players[0] == "" || m.Players[0] == m.Players[1] || m.Winner < 0 || m.Winner > 2 || m.Finished <= 0 || m.Turns < 0 {
		return invalidResult
	}
	for _, f := range m.Factions {
		if _, ok := s.heroes[f]; !ok {
			return fmt.Errorf("%w: invalid faction", invalidResult)
		}
	}
	return s.commitResult(m)
}

func (m result) row(side int, opponent string) map[string]any {
	outcome := "loss"
	if m.Winner == 2 {
		outcome = "draw"
	} else if m.Winner == side {
		outcome = "win"
	}
	return map[string]any{
		"id": m.ID, "outcome": outcome, "opponent": opponent, "deck": m.Decks[side],
		"faction": m.Factions[side], "opponentFaction": m.Factions[1-side], "turns": m.Turns,
		"reason": m.Reason, "finished": m.Finished, "content": m.Content, "rosterVersion": m.RosterVersion,
	}
}

type matchPage struct {
	Items []json.RawMessage `json:"items"`
	Next  string            `json:"next"`
}
