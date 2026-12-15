using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class ImpactTests
{
    static Event Hit(string type,int value,int id=2)=>new(){Type=type,Target=id,Value=value};

    [Theory]
    [InlineData(2,2,0)]
    [InlineData(2,5,3)]
    [InlineData(10,40,30)]
    public void OnlyOverflowDamagesHealth(int absorbed,int gross,int expected) {
        var frame=new View { Events={ Hit("armor",-absorbed),Hit("damage",gross),Hit("heal",gross,1) } };
        var before=frame.Clone();
        var visible=ImpactEvents.Visible(frame.Events).ToList();
        Assert.Equal(-absorbed,visible[0].Value);
        Assert.Equal(expected,visible.Where(e=>e.Type=="damage").Sum(e=>e.Value));
        Assert.Equal(expected==0?2:3,visible.Count);
        Assert.Equal(gross,visible[^1].Value);
        Assert.Equal(before,frame);
    }

    [Fact] public void ConsecutiveHitsSpendEachAbsorptionOnce() {
        Event[] events=[Hit("armor",4),Hit("damage",1),Hit("armor",-3),Hit("damage",3),
            Hit("armor",-1),Hit("damage",5),Hit("damage",3),Hit("armor",-2),Hit("damage",3,1),
            Hit("armor",-1),Hit("block",0,8),Hit("damage",2)];
        Assert.Equal([1,4,3,3,2],ImpactEvents.Visible(events).Where(e=>e.Type=="damage").Select(e=>e.Value));
    }
}
