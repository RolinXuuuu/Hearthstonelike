using System.Text.Json;
using Ember.Model;
using Xunit;

public class RosterTests
{
    record Example(string Name, int ClassId, int[] Cards, bool Valid);
    record Suite(CardRule[] Fixtures, Example[] Cases);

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
