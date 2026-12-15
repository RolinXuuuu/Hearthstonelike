using Ember.Model;
using System.Text.Json;

namespace Ember.Storage;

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
