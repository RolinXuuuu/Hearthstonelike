using Ember.Precheck;
using Ember.Wire;
using Xunit;

public class RepeatPracticeTests
{
    [Fact]
    public void OnlyTheVisibleCompletedPracticeCanBeRepeated()
    {
        var end=new View{Phase=ViewPhase.Over,Version=31};
        Assert.True(BattleChecks.CanRepeat(Op.Bot,end,end,false));
        Assert.False(BattleChecks.CanRepeat(Op.Bot,end,end,true));
        Assert.False(BattleChecks.CanRepeat(Op.Bot,end.Clone(),end,false));
        Assert.False(BattleChecks.CanRepeat(Op.Bot,null,end,false));
        Assert.False(BattleChecks.CanRepeat(Op.Create,end,end,false));
        Assert.False(BattleChecks.CanRepeat(Op.Join,end,end,false));
        Assert.False(BattleChecks.CanRepeat(null,end,end,false));
        end.Phase=ViewPhase.Main;
        Assert.False(BattleChecks.CanRepeat(Op.Bot,end,end,false));
    }
}
