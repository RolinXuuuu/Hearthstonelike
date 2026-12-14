using System.Text.Json;

namespace Ember.Model;

public record Card(int Id, string Name, int Faction, string Kind, int Cost, int Attack, int Health, string Text, string Art);
public record Deck(string Name, int Faction, List<int> Cards)
{
    public Deck Copy() => new(Name, Faction, [.. Cards]);
    public bool Allowed(Card c) => c.Id >= 10001 && (c.Faction == 0 || c.Faction == Faction);
    public bool Add(Card c)
    {
        if (!Allowed(c) || Cards.Count >= 30 || Cards.Count(x => x == c.Id) >= 2) return false;
        Cards.Add(c.Id);
        return true;
    }
    public bool Valid(Dictionary<int, Card> data) => Faction is 1 or 2 && Cards.Count == 30 &&
        Cards.All(id => data.TryGetValue(id, out var c) && Allowed(c)) && Cards.GroupBy(x => x).All(g => g.Count() <= 2);
}
public record Catalogue(List<Card> Cards, List<List<int>> Presets)
{
    public static Catalogue Parse(string json) => JsonSerializer.Deserialize<Catalogue>(json, JsonSerializerOptions.Web)!;
    public List<Deck> Defaults() => Presets.Select((ids, i) => new Deck(i == 0 ? "逐日之火" : "深潮回响", i+1,
        ids.SelectMany(x => new[]{x,x}).ToList())).ToList();
}
public static class DeckStore
{
    public static List<Deck> Load(string path, Catalogue source)
    {
        if (!File.Exists(path)) return source.Defaults();
        var decks = JsonSerializer.Deserialize<List<Deck>>(File.ReadAllText(path));
        if (decks == null || decks.Count == 0 || decks.Any(d=>d == null || d.Cards == null || d.Name == null || d.Faction is not (1 or 2)))
            throw new InvalidDataException("套牌文件格式错误");
        return decks;
    }
    public static void Save(string path, List<Deck> decks)
    {
        string temp = path + ".new";
        File.WriteAllText(temp, JsonSerializer.Serialize(decks));
        File.Move(temp, path, true);
    }
}
