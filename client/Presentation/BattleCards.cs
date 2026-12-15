using Ember.Model;
using Ember.Wire;

namespace Ember.Presentation;

// The host can receive the room catalogue before the first playable view.
internal sealed class BattleCards(IReadOnlyDictionary<int, Card> defaults)
{
    IReadOnlyDictionary<int, Card>? room;
    public Card this[int id] => (room ?? defaults)[id];
    public void Reset() => room = null;

    public void Accept(Reply reply)
    {
        if (reply.Faces.Count == 0) return;
        room = reply.Faces.ToDictionary(f => f.Id, f =>
            new Card(f.Id, f.Name, f.Faction, f.Kind, f.Cost, f.Attack, f.Health, f.Text, f.Art));
    }
}
