namespace Ember.Model;

public sealed record CardLink(int Card, string Kind);

public sealed class CardIndex
{
    readonly Dictionary<int, Card> faces;
    readonly Dictionary<int, List<CardLink>> incoming = [];
    public CardIndex(IEnumerable<Card> cards)
    {
        faces = cards.ToDictionary(c => c.Id);
        foreach (var face in faces.Values)
        {
            var seen = new HashSet<int>();
            foreach (var link in face.Links)
            {
                if (!faces.TryGetValue(link.Card, out var other) || !face.Implemented || !other.Implemented ||
                    !seen.Add(link.Card) || link.Card == face.Id ||
                    link.Kind is not ("summon" or "gain" or "equip" or "enemy" or "legacy" or "transform"))
                    throw new InvalidDataException($"关联卡牌无效：{face.Id} → {link.Card}");
                if (!incoming.TryGetValue(link.Card, out var sources)) incoming.Add(link.Card, sources = []);
                sources.Add(new(face.Id, "source"));
            }
        }
    }
    public Card? Find(int id) => faces.GetValueOrDefault(id);
    public IEnumerable<CardLink> Links(int id)
    {
        if (!faces.TryGetValue(id, out var card)) yield break;
        foreach (var link in card.Links) yield return link;
        if (incoming.TryGetValue(id, out var parents))
            foreach (var link in parents) yield return link;
    }
}

// Only the card that opened the viewer carries live costs or stats. Related prints are public definitions.
public sealed class CardTrail(CardIndex index, Card root)
{
    readonly List<Card> waypoints = [root];
    public Card Current => waypoints[^1];
    public Card? Original => index.Find(Current.Id);
    public bool CanReturn => waypoints.Count > 1;
    public IEnumerable<CardLink> Links => index.Links(Current.Id);

    public bool Follow(int id)
    {
        if (index.Find(id) is not { } card || !Links.Any(l => l.Card == id)) return false;
        int at = waypoints.FindIndex(c => c.Id == id);
        if (at < 0) waypoints.Add(card);
        else waypoints.RemoveRange(at + 1, waypoints.Count - at - 1);
        return true;
    }
    public bool Back()
    {
        if (!CanReturn) return false;
        waypoints.RemoveAt(waypoints.Count - 1);
        return true;
    }
}
