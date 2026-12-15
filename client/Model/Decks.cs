using System.Text.Json;

namespace Ember.Model;

public record Card(int Id, string Name, int Faction, string Kind, int Cost, int Attack, int Health, string Text, string Art);
public record Deck(string Name, int Faction, List<int> Cards)
{
    public Deck Copy() => new(Name, Faction, [.. Cards]);
}
public record Catalogue(List<Card> Cards, List<List<int>> Presets)
{
    public static Catalogue Parse(string json) => JsonSerializer.Deserialize<Catalogue>(json, JsonSerializerOptions.Web)!;
    public List<Deck> Defaults() => Presets.Select((ids, i) => new Deck(i == 0 ? "逐日之火" : "深潮回响", i+1,
        ids.SelectMany(x => new[]{x,x}).ToList())).ToList();
}
public sealed class DeckBook(Catalogue catalogue,List<Deck> decks)
{
    public Dictionary<int,Card> Cards { get; set; }=catalogue.Cards.ToDictionary(c=>c.Id);
    public List<Deck> Decks { get; set; }=decks;
    public int Selected { get; set; }
    public Deck Current => Decks[Selected];
}
