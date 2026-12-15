using Ember.Precheck;
using Ember.Wire;
using Xunit;

public class PlacementTests
{
    [Fact] public void EveryOpeningIncludingBothEdgesIsReachable() {
        for(int count=0;count<7;count++) {
            Assert.Equal(0,BattleChecks.Insertion(190,494,count));
            Assert.Equal(count,BattleChecks.Insertion(1358,494,count));
            for(int pos=0;pos<=count;pos++) {
                float x=BattleChecks.SlotX(pos,count+1);
                Assert.Equal(pos,BattleChecks.Insertion(x,494,count));
                for(int i=0;i<count;i++) {
                    float shifted=BattleChecks.SlotX(i>=pos?i+1:i,count+1);
                    Assert.True(Math.Abs(shifted-x)>=157);
                }
            }
        }
    }
    [Theory]
    [InlineData(89,439,3)]
    [InlineData(1490,408,3)]
    [InlineData(800,300,6)]
    [InlineData(800,663,1)]
    [InlineData(800,448,7)]
    public void RejectsWrongRowAndFullBoard(int x,int y,int count)=>Assert.Equal(-1,BattleChecks.Insertion(x,y,count));

    [Fact] public void ATargetedSummonKeepsItsPhysicalCopyAndPosition() {
        var legal=new List<Command>();
        foreach(int card in new[]{48,101})foreach(int target in new[]{3,4})foreach(int pos in new[]{0,1,2})
            legal.Add(new(){Kind=Kind.Play,Source=card==48?0:1,Instance=card,Target=target,Position=pos});
        var pinned=BattleChecks.AtPosition(legal,101,1);
        Assert.Equal(2,pinned.Count);
        Assert.Same(legal[10],BattleChecks.Target(pinned,4));
        Assert.Null(BattleChecks.Target(pinned,5));
        Assert.Empty(BattleChecks.AtPosition(legal,48,3));
        Assert.Empty(BattleChecks.AtPosition(legal,49,2));
    }
}
