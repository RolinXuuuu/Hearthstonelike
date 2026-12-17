using Ember.Model;
using System.Text.Json;

namespace Ember.Storage;

public static class DeckStore
{
    public static (string Path,List<Deck> Decks,string Notice) Open(string primary,Catalogue source)
    {
        var recovered=primary+".recovered";
        foreach(var path in new[]{primary,recovered}) {
            if(!File.Exists(path))continue;
            try {
                return (path,Load(path,source),path==primary?"":"已读取恢复的本地套牌");
            } catch(Exception ex) when(ex is IOException or JsonException or InvalidDataException or UnauthorizedAccessException) {
                // Keep a damaged primary intact and keep using the same recovery file on restart.
            }
        }
        if(File.Exists(primary) || File.Exists(recovered))
            return (recovered,source.Defaults(),"本地套牌无法读取，已使用预组。编辑后将存入恢复文件");
        return (primary,source.Defaults(),"");
    }
    public static List<Deck> Load(string path, Catalogue source)
    {
        if (!File.Exists(path)) return source.Defaults();
        var decks = JsonSerializer.Deserialize<List<Deck>>(File.ReadAllText(path));
        if (decks == null || decks.Count == 0 || decks.Any(d=>d == null || d.Cards == null || d.Name == null ||
            !source.Roster.Valid(d.Faction,d.Cards,false)))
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
