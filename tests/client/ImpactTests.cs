using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class ImpactTests
{
    static Event Hit(EventType type,int value,int id=2)=>new(){Type=type,Target=id,Value=value};

    [Theory]
    [InlineData(2,2,0)]
    [InlineData(2,5,3)]
    [InlineData(10,40,30)]
    public void OnlyOverflowDamagesHealth(int absorbed,int gross,int expected) {
        var frame=new View { Events={ Hit(EventType.Armor,-absorbed),Hit(EventType.Damage,gross),Hit(EventType.Heal,gross,1) } };
        var before=frame.Clone();
        var visible=ImpactEvents.Visible(frame.Events).ToList();
        Assert.Equal(-absorbed,visible[0].Value);
        Assert.Equal(expected,visible.Where(e=>e.Type==EventType.Damage).Sum(e=>e.Value));
        Assert.Equal(expected==0?2:3,visible.Count);
        Assert.Equal(gross,visible[^1].Value);
        Assert.Equal(before,frame);
    }

    [Fact] public void ConsecutiveHitsSpendEachAbsorptionOnce() {
        Event[] events=[Hit(EventType.Armor,4),Hit(EventType.Damage,1),Hit(EventType.Armor,-3),Hit(EventType.Damage,3),
            Hit(EventType.Armor,-1),Hit(EventType.Damage,5),Hit(EventType.Damage,3),Hit(EventType.Armor,-2),Hit(EventType.Damage,3,1),
            Hit(EventType.Armor,-1),Hit(EventType.Block,0,8),Hit(EventType.Damage,2)];
        Assert.Equal([1,4,3,3,2],ImpactEvents.Visible(events).Where(e=>e.Type==EventType.Damage).Select(e=>e.Value));
    }
}
