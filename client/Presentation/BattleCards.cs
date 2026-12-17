using Ember.Model;
using Ember.Wire;

namespace Ember.Presentation;

// The host can receive the room catalogue before the first playable view.
internal sealed class BattleCards(IReadOnlyDictionary<int, Card> defaults)
{
    IReadOnlyDictionary<int, Card>? room;
    CardIndex? index;
    public CardIndex Index => index ??= new CardIndex(
        room==null?defaults.Values:defaults.Keys.Union(room.Keys).Select(id=>this[id]));
    public Card this[int id] => room?.GetValueOrDefault(id) ?? defaults.GetValueOrDefault(id)
        ?? new Card(id,$"卡牌 #{id}",0,"",0,0,0,"","");
    public void Reset() {room=null;index=null;}

    public void Accept(Reply reply)
    {
        if (reply.Faces.Count == 0) return;
        index=null;
        room = reply.Faces.ToDictionary(f => f.Id, f => {
            var face=new Card(f.Id,f.Name,f.Faction,f.Kind,f.Cost,f.Attack,f.Health,f.Text,f.Art);
            return defaults.TryGetValue(f.Id,out var data)
                ? data with { Name=f.Name, Faction=f.Faction, Kind=f.Kind, Cost=f.Cost, Attack=f.Attack,
                    Health=f.Health, Text=f.Text, Art=f.Art }
                : face;
        });
    }
}
