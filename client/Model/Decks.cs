using System.Text.Json;

namespace Ember.Model;

public record Card(int Id, string Name, int Faction, string Kind, int Cost, int Attack, int Health, string Text, string Art)
{
    public int[] ClassIds { get; init; } = [];
    public int[] Runes { get; init; } = [];
    public int Limit { get; init; }
    public string Rarity { get; init; } = "";
    public string School { get; init; } = "";
    public string[] Races { get; init; } = [];
    public string[] Keywords { get; init; } = [];
    public CardLink[] Links { get; init; } = [];
    public string Pack { get; init; } = "";
    public string Artist { get; init; } = "";
}
public record Deck(string Name, int Faction, List<int> Cards)
{
    public string Id {get;init;}="";
    public int Revision {get;init;}
    public Deck Copy() => this with {Cards=[.. Cards]};
}
public record Profile(string Username,int Gold,Dictionary<int,int> Owned,Dictionary<int,int> Prices,List<Deck> Decks,string RosterVersion="");
public record MatchRow(string Id,string Outcome,string Opponent,string Deck,int Faction,int OpponentFaction,int Turns,string Reason,long Finished);
public record MatchPage(List<MatchRow> Items,string Next);
public record Catalogue(List<Card> Cards, List<HeroClass> Classes,string RosterVersion="",string CatalogueVersion="")
{
    static readonly Lazy<Catalogue> bundled = new(() => {
        using var data = typeof(Catalogue).Assembly.GetManifestResourceStream("hearthstonelike.cards.json")
            ?? throw new InvalidDataException("找不到内置卡表");
        return JsonSerializer.Deserialize<Catalogue>(data, JsonSerializerOptions.Web)!;
    });
    public static Catalogue BuiltIn => bundled.Value;
    public CardIndex Index { get; } = new(Cards);
    public Roster Roster {get;} = new(Classes, Cards.Where(c => c.Limit != 0)
        .Select(c => new CardRule(c.Id, c.ClassIds, c.Limit, c.Runes)));
    public static Catalogue Parse(string json) => JsonSerializer.Deserialize<Catalogue>(json, JsonSerializerOptions.Web)!;
    public List<Deck> Defaults() => Classes.Select(h => new Deck(h.Preset, h.Id, [.. h.Deck])).ToList();
}
