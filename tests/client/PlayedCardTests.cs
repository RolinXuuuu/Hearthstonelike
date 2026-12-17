using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class PlayedCardTests
{
    static View Hand()=>new(){Players={new Player{Hand={new HandSlot{Card=1069501,Instance=3},
        new HandSlot{Card=1069501,Instance=9},new HandSlot{Card=1111365,Instance=6}}},new Player()}};

    [Fact] public void UsesDepartedInstanceAndNeverAnIdenticalSurvivor() {
        var before=Hand();var next=Hand();next.Version++;
        next.Events.Add(new Event{Type=EventType.Play,Source=1,Value=1069501});
        Assert.Null(PlayedCard.Find(before,next,3));
        next.Players[0].Hand.RemoveAt(1);
        Assert.Equal(new PlayedCard(1069501,1,9,true,false),PlayedCard.Find(before,next,3));
        next.Players[0].Hand.RemoveAt(0);
        Assert.Equal(9,PlayedCard.Find(before,next,9)!.Instance);
        next.Version++;
        Assert.Null(PlayedCard.Find(before,next,9));
    }

    [Fact] public void RivalSecretIsFaceDownButPublicCounterIsVisible() {
        var before=Hand();var next=Hand();next.Version++;
        next.Events.Add(new Event{Type=EventType.Secret,Source=2,Value=9000});
        Assert.Equal(new PlayedCard(0,-1,0,false,true),PlayedCard.Find(before,next,0));
        next.Events[0].Type=EventType.Counter;
        Assert.Equal(new PlayedCard(9000,-1,0,false,false),PlayedCard.Find(before,next,0));
        next.Events[0].Type=EventType.Draw;
        Assert.Null(PlayedCard.Find(before,next,0));
    }
}
