package main

import (
	"slices"
	"strings"
	"time"

	bolt "go.etcd.io/bbolt"
)

type purchaseRequest struct {
	CardID, Target int
	AllFree        bool
}

// Target is the desired number owned, so replaying an order never buys another copy.
func (s *service) purchase(token string, in purchaseRequest) (snapshot, error) {
	return s.profile(token, func(tx *bolt.Tx, p *player) error {
		added := map[int]int{}
		if in.AllFree {
			if in.CardID != 0 || in.Target != 0 {
				return badInput
			}
			for id, price := range s.prices {
				copies := s.rules[id].Limit
				if price == 0 && p.Owned[id] < copies {
					added[id] = copies - p.Owned[id]
				}
			}
		} else {
			if _, ok := s.prices[in.CardID]; !ok || in.Target < 1 || in.Target > s.rules[in.CardID].Limit {
				return badInput
			}
			if n := in.Target - p.Owned[in.CardID]; n > 0 {
				added[in.CardID] = n
			}
		}
		if len(added) == 0 {
			return nil
		}
		before := p.Gold
		for id, n := range added {
			price := s.prices[id]
			if price < 0 || price > p.Gold/n {
				return insufficientGold
			}
			p.Gold -= price * n
			p.Owned[id] += n
		}
		return put(tx.Bucket(orders), []byte(randomID()), map[string]any{
			"playerId": p.ID, "time": time.Now().Unix(), "cards": added, "goldDelta": p.Gold - before, "balance": p.Gold,
		})
	})
}

func (p player) index(id string) int {
	return slices.IndexFunc(p.Decks, func(d deck) bool { return d.ID == id })
}

func (s *service) saveDeck(token, id string, d deck) (snapshot, error) {
	d.Name = strings.TrimSpace(d.Name)
	return s.profile(token, func(_ *bolt.Tx, p *player) error {
		if err := s.validate(d, p.Owned, false); err != nil {
			return err
		}
		if id == "" {
			if len(p.Decks) >= 50 {
				return deckLimit
			}
			d.ID, d.Revision = randomID(), 1
			p.Decks = append(p.Decks, d)
		} else {
			d.ID = id
			i := p.index(d.ID)
			if i < 0 || p.Decks[i].Revision != d.Revision {
				return conflict
			}
			d.Revision++
			p.Decks[i] = d
		}
		return nil
	})
}

func (s *service) deleteDeck(token, id string, revision int) (snapshot, error) {
	return s.profile(token, func(_ *bolt.Tx, p *player) error {
		i := p.index(id)
		if i < 0 || p.Decks[i].Revision != revision {
			return conflict
		}
		if len(p.Decks) == 1 {
			return lastDeck
		}
		p.Decks = slices.Delete(p.Decks, i, i+1)
		return nil
	})
}
