using Ember.Model;

namespace Ember.Precheck;

public static class DeckChecks
{
    public static bool Allowed(this Deck deck,Card c) =>
        c.Id >= 10001 && (c.Faction == 0 || c.Faction == deck.Faction);

    public static bool Add(this Deck deck,Card c,int owned=2)
    {
        if (!deck.Allowed(c) || deck.Cards.Count >= 30 || deck.Cards.Count(x => x == c.Id) >= Math.Min(owned,2)) return false;
        deck.Cards.Add(c.Id);
        return true;
    }

    public static bool Playable(this Deck deck,DeckBook book) =>
        deck.Valid(book.Cards) && deck.Cards.GroupBy(x=>x).All(g=>g.Count()<=book.Owned(g.Key));

    public static bool Valid(this Deck deck,IReadOnlyDictionary<int,Card> data) =>
        deck.Faction is 1 or 2 && deck.Cards.Count == 30 &&
        deck.Cards.All(id => data.TryGetValue(id, out var c) && deck.Allowed(c)) &&
        deck.Cards.GroupBy(x => x).All(g => g.Count() <= 2);
}
