using System.Text.Json;

namespace Ember.Model;

public record Card(int Id, string Name, int Faction, string Kind, int Cost, int Attack, int Health, string Text, string Art);
public record Deck(string Name, int Faction, List<int> Cards)
{
    public string Id {get;init;}="";
    public int Revision {get;init;}
    public Deck Copy() => this with {Cards=[.. Cards]};
}
public record Profile(string Username,int Gold,Dictionary<int,int> Owned,Dictionary<int,int> Prices,List<Deck> Decks);
public record MatchRow(string Id,string Outcome,string Opponent,string Deck,int Faction,int OpponentFaction,int Turns,string Reason,long Finished);
public record MatchPage(List<MatchRow> Items,string Next);
public record Catalogue(List<Card> Cards, List<List<int>> Presets)
{
    public static Catalogue Parse(string json) => JsonSerializer.Deserialize<Catalogue>(json, JsonSerializerOptions.Web)!;
    public List<Deck> Defaults() => Presets.Select((ids, i) => new Deck(i == 0 ? "逐日之火" : "深潮回响", i+1,
        ids.SelectMany(x => new[]{x,x}).ToList())).ToList();
}
