using System.Text.Json;
using Ember.Model;
using Ember.Precheck;
using Xunit;

public class RosterTests
{
    record Example(string Name, int ClassId, int[] Cards, bool Valid);
    record Suite(CardRule[] Fixtures, Example[] Cases);

    [Fact]
    public void ClassChangeKeepsOnlyCompatibleCardsAndNeverMutatesOriginal()
    {
        var source=Catalogue.Parse(File.ReadAllText(Path.Combine(AppContext.BaseDirectory,"cards.json")));
        var book=new DeckBook(source,source.Defaults());
        foreach(var deck in book.Decks)
        foreach(var id in book.Roster.Heroes.Keys)
        {
            var changed=deck.ChangeClass(id,book);
            Assert.Equal(id,changed.Faction);
            Assert.NotSame(deck.Cards,changed.Cards);
            Assert.Equal(deck.Cards.Where(cid=>book.Cards[cid].ClassIds.Any(f=>f==0 || f==id)),changed.Cards);
            Assert.True(book.Roster.Valid(id,changed.Cards,false));
            Assert.Equal(30,deck.Cards.Count);
        }
        Assert.Equal(1262,book.Cards.Keys.Sum(book.Owned));
        Assert.Equal(0,book.Owned(9101));
        Assert.Equal(0,book.Owned(9008));
        Assert.Throws<InvalidDataException>(()=>book.SaveLocal(null,new Deck("跨职业",1,[1000008]),_=>Assert.Fail()));
    }

    [Fact]
    public void SharedConstructionContract()
    {
        var root = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "../../../../../"));
        var data = JsonSerializer.Deserialize<Suite>(File.ReadAllText(Path.Combine(root, "tests/content/decks.json")), JsonSerializerOptions.Web)!;
        var roster = Roster.Parse(File.ReadAllText(Path.Combine(root, "content/config/roster.json")));
        Assert.Equal(11, roster.Heroes.Count);
        Assert.Equal(673, roster.Rules.Count);
        foreach (var h in roster.Heroes.Values)
        {
            Assert.True(roster.Valid(h.Id, h.Deck, true));
            Assert.False(roster.Valid(h.Id, h.Deck[..29], true));
            Assert.True(roster.Valid(h.Id, h.Deck[..29], false));
            Assert.False(roster.Valid(h.Id, [.. h.Deck, 1001372], false));
        }
        var extended = new Roster(roster.Heroes.Values, roster.Rules.Values.Concat(data.Fixtures));
        foreach (var c in data.Cases) Assert.True(extended.Valid(c.ClassId, c.Cards, false) == c.Valid, c.Name);
    }
}
