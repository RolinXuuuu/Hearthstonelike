using System.Text.Json;

namespace Ember.Model;

public sealed record CardRule(int Id, int[] ClassIds, int Limit, int[] Runes)
{
    public bool Allows(int hero) => ClassIds.Contains(0) || ClassIds.Contains(hero);
}

public sealed record HeroSkill(int Id, string Name, string Text, int Cost, string Effect, string Target);
public sealed record HeroClass(int Id, string Key, string Name, string Hero, string Color, string Preset, int[] Deck, HeroSkill Power);

public sealed class Roster
{
    public IReadOnlyDictionary<int, HeroClass> Heroes { get; }
    public IReadOnlyDictionary<int, CardRule> Rules { get; }

    public Roster(IEnumerable<HeroClass> heroes, IEnumerable<CardRule> cards)
    {
        Heroes = heroes.ToDictionary(h => h.Id);
        Rules = cards.ToDictionary(c => c.Id);
        var powers = Heroes.Values.Select(h => h.Power.Id).ToHashSet();
        if (Heroes.Count == 0 || powers.Count != Heroes.Count || powers.Any(id => id <= 0))
            throw new InvalidDataException("职业技能配置无效");
        foreach (var rule in Rules.Values)
            if (rule.Id <= 0 || powers.Contains(rule.Id) || rule.Limit is < 1 or > 2 ||
                rule.ClassIds.Length == 0 || rule.ClassIds.Any(id => id == 0 ? rule.ClassIds.Length != 1 : !Heroes.ContainsKey(id)) ||
                rule.Runes.Length != 3 || rule.Runes.Any(n => n is < 0 or > 3))
                throw new InvalidDataException($"构筑限制无效：{rule.Id}");
        foreach (var h in Heroes.Values)
            if (h.Id < 1 || !Valid(h.Id, h.Deck, true)) throw new InvalidDataException($"预组无效：{h.Name}");
    }

    public static Roster Parse(string json)
    {
        using var doc = JsonDocument.Parse(json);
        var root = doc.RootElement;
        return new Roster(root.GetProperty("classes").Deserialize<HeroClass[]>(JsonSerializerOptions.Web)!,
            root.GetProperty("cards").Deserialize<CardRule[]>(JsonSerializerOptions.Web)!);
    }

    public bool Valid(int hero, IReadOnlyList<int> cards, bool complete)
    {
        if (!Heroes.ContainsKey(hero) || cards.Count > 30 || complete && cards.Count != 30) return false;
        Span<int> runes = stackalloc int[3];
        runes.Clear();
        var used = new Dictionary<int, int>();
        foreach (int id in cards)
        {
            if (!Rules.TryGetValue(id, out var rule) || !rule.Allows(hero)) return false;
            used[id] = used.GetValueOrDefault(id) + 1;
            if (used[id] > rule.Limit) return false;
            for (int i = 0; i < 3; i++) runes[i] = Math.Max(runes[i], rule.Runes[i]);
        }
        return runes[0] + runes[1] + runes[2] <= 3;
    }
}
