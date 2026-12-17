using Ember.Wire;

namespace Ember.Presentation;

public static class ImpactEvents
{
    // The wire carries gross damage for triggers such as lifesteal. Only the
    // immediately preceding armor loss on that hero belongs to this hit.
    public static IEnumerable<Event> Visible(IEnumerable<Event> events) {
        Event? previous=null;
        foreach(var e in events) {
            if(e is { Type:EventType.Damage, Target:1 or 2 } && previous is { Type:EventType.Armor, Value:<0 }
                && previous.Target==e.Target) {
                if(e.Value+previous.Value>0) {
                    var net=e.Clone();net.Value+=previous.Value;
                    yield return net;
                }
            } else yield return e;
            previous=e;
        }
    }
}
