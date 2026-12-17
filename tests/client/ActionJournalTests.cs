using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class ActionJournalTests
{
    static View Frame(int version,params Event[] actions)=>new(){Turn=4,Version=version,
        Players={new Player{Faction=2,PowerId=9102},new Player{Faction=7,PowerId=9107}},Events={actions}};

    [Fact] public void KeepsPreCombatIdentitiesAndIgnoresRepeatedViews() {
        var log=new ActionJournal();var start=Frame(0);
        start.Players[0].Board.Add(new Unit{Id=5,Card=47});
        start.Players[1].Board.Add(new Unit{Id=7,Card=38});
        log.Accept(start);
        var end=Frame(1,new Event{Type=EventType.Attack,Source=5,Target=7},new Event{Type=EventType.Death,Source=7});
        log.Accept(end);log.Accept(end.Clone());log.Accept(start);
        Assert.Equal(new JournalEntry(4,0,EventType.Attack,47,0,38,0){Version=1},Assert.Single(log.Entries));
        log.Accept(Frame(2,new Event{Type=EventType.Attack,Source=2,Target=1}));
        Assert.Equal(new JournalEntry(4,1,EventType.Attack,0,7,0,2){Version=2},log.Entries[0]);
        Assert.Equal(47,Assert.Single(log.VisibleAt(1)).Card);
    }

    [Fact] public void PowerActivationIsOneActionEvenWithMultipleCasts() {
        var log=new ActionJournal();log.Accept(Frame(0));
        var power=new Event{Type=EventType.Cast,Source=1,Target=2,Value=9102};
        var after=Frame(1,power,power.Clone(),new Event{Type=EventType.Cast,Value=20,Source=1});
        after.Players[0].PowerUsed=true;log.Accept(after);
        Assert.Equal(new JournalEntry(4,0,EventType.Cast,9102,0,0,7){Version=1},Assert.Single(log.Entries));
        log.Accept(Frame(2));
        after=Frame(3);after.Players[0].PowerUsed=true;log.Accept(after);
        Assert.Equal(2,log.Entries.Count);
        Assert.Equal(0,log.Entries[0].TargetHero);
    }

    [Fact] public void ConcealedEventsHaveNoBackDoorToACardFace() {
        var log=new ActionJournal();var hidden=Frame(1,new Event{Type=EventType.Secret,Source=2,Target=1,Value=19},
            new Event{Type=EventType.Draw,Source=2,Value=30});
        hidden.Players[1].Secrets.Add(19);log.Accept(hidden);
        Assert.Equal(new JournalEntry(4,1,EventType.Secret,0,0,0,0){Version=1},Assert.Single(log.Entries));
        log.Accept(Frame(2,new Event{Type=EventType.Reveal,Source=2,Value=19,Target=1},
            new Event{Type=EventType.Counter,Source=1,Value=100},new Event{Type=EventType.Cast,Source=1,Value=100}));
        Assert.Equal(new[]{100,19,0},log.Entries.Select(x=>x.Card));
        log.Clear();Assert.Empty(log.Entries);
    }

    [Fact] public void RetainsLast32ActionsAndDiscardsOldSeat() {
        var log=new ActionJournal();
        for(int i=1;i<=42;i++)log.Accept(Frame(i,new Event{Type=EventType.Play,Source=1,Value=i}));
        Assert.Equal(32,log.Entries.Count);Assert.Equal(11,log.Entries[^1].Card);
        var reverse=Frame(1);reverse.Side=1;log.Accept(reverse);
        Assert.Empty(log.Entries);
    }
}
