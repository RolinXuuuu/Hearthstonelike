using Ember.Model;

namespace Ember.Precheck;

public static class DeckChecks
{
    public static Deck ChangeClass(this Deck deck,int hero,DeckBook book)
    {
        if(!book.Roster.Heroes.ContainsKey(hero)) throw new ArgumentOutOfRangeException(nameof(hero));
        return deck with {Faction=hero, Cards=deck.Cards.Where(id=>book.Roster.Rules[id].Allows(hero)).ToList()};
    }

    public static bool Allowed(this Deck deck,Card c) =>
        c.Limit > 0 && (c.ClassIds.Contains(0) || c.ClassIds.Contains(deck.Faction));

    public static string? AddError(this Deck deck,Card c,DeckBook book)
    {
        if (!deck.Allowed(c)) return "职业不符";
        int count=deck.Cards.Count(x => x == c.Id);
        if (count >= c.Limit) return c.Limit == 1 ? "传说卡限一张" : "同名牌限两张";
        if (count >= book.Owned(c.Id)) return "持有张数不足";
        if (deck.Cards.Count >= 30) return "套牌已满";
        if (!book.Roster.Valid(deck.Faction, [..deck.Cards, c.Id], false)) return "符文组合冲突";
        return null;
    }

    public static bool Add(this Deck deck,Card c,DeckBook book)
    {
        if(deck.AddError(c,book) != null) return false;
        deck.Cards.Add(c.Id);
        return true;
    }

    public static string? EntryIssue(this Deck deck,DeckBook book) {
        if(!book.Roster.Valid(deck.Faction,deck.Cards,true)) return "套牌不完整，请先编辑";
        foreach(var group in deck.Cards.GroupBy(x=>x)) {
            if(group.Count()>book.Owned(group.Key)) return "持有张数不足";
            var card=book.Cards[group.Key];
            if(!card.Implemented) return $"「{card.Name}」暂未开放实战";
        }
        return null;
    }

    public static bool Playable(this Deck deck,DeckBook book) => deck.EntryIssue(book)==null;
}
