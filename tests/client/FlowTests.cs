using Ember.Model;
using Ember.Network;
using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class FlowTests
{
    [Fact] public void SimultaneousMulliganKeepsMaskAndOnlyRetriesOnce() {
        var flight=new InFlight();
        var mask=new Command{Kind=Kind.Keep, Source=5};
        flight.Sent(new Request{Seq=1,Command=mask});
        var r=new Reply{View=new View{Version=1,Phase="mulligan",Legal={mask}}};
        Assert.Null(flight.Accept(r)); Assert.NotNull(flight.Pending);
        r.Error="STALE";
        Assert.Equal(mask,flight.Accept(r)); Assert.Null(flight.Accept(r));
        flight.Sent(new Request{Seq=1,Command=mask});
        r.View.Legal.Clear(); Assert.Null(flight.Accept(r));
        flight.Sent(new Request{Seq=1,Command=mask});
        r.View.Legal.Add(mask);r.Token="resume";
        Assert.Null(flight.Accept(r));Assert.Null(flight.Pending);
    }
    readonly Catalogue source=Catalogue.Parse(File.ReadAllText(Path.Combine(AppContext.BaseDirectory,"cards.json")));
    [Fact] public void PresetsAreLegal() {
        var data=source.Cards.ToDictionary(c=>c.Id);
        Assert.Equal(60,source.Cards.Count(c=>c.Id>=10001));
        Assert.All(source.Defaults(),d=>Assert.True(d.Valid(data)));
    }
    [Fact] public void CopyLimitsAndFaction() {
        var d=new Deck("test",1,[]);
        var first=source.Cards.First();
        Assert.True(d.Add(first)); Assert.True(d.Add(first)); Assert.False(d.Add(first));
        Assert.False(d.Add(source.Cards.First(c=>c.Faction==2)));
        d.Copy().Cards.Clear(); Assert.Equal(2,d.Cards.Count);
    }
    [Fact] public void MissingCardRemainsInDraft() {
        string path=Path.GetTempFileName();
        try {
            var decks=source.Defaults();decks[0].Cards[0]=89999;
            DeckStore.Save(path,decks);
            var loaded=DeckStore.Load(path,source)[0];
            Assert.False(loaded.Valid(source.Cards.ToDictionary(c=>c.Id)));
            Assert.Equal(89999,loaded.Cards[0]);
        } finally {File.Delete(path);}
    }
    [Fact] public void ReconnectAndSkipDiscardOldAnimations() {
        var t=new Timeline();
        t.Accept(new Reply {View=new View {Version=1}});
        t.Accept(new Reply {Token="resume",View=new View {Version=5}});
        Assert.Equal(5,t.Next(0,false)!.Version);
        t.Accept(new Reply{View=new View{Version=6}});t.Accept(new Reply{View=new View{Version=7}});
        Assert.Equal(7,t.Next(0,true)!.Version); Assert.False(t.Waiting);
    }
}
