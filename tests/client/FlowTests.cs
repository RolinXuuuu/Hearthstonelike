using Ember.Model;
using Ember.Network;
using Ember.Presentation;
using Ember.Precheck;
using Ember.Storage;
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
    [Fact] public void JoinRequiresSixAsciiDigitsAndAPlayableDeck() {
        var book=new DeckBook(source,source.Defaults());
        Assert.Null(LobbyChecks.EntryError(book,Op.Create,""));
        Assert.Null(LobbyChecks.EntryError(book,Op.Bot,""));
        Assert.Null(LobbyChecks.EntryError(book,Op.Join,"123456"));
        foreach(var code in new[]{"","12345","１２３４５６","1x3456"})
            Assert.NotNull(LobbyChecks.EntryError(book,Op.Join,code));
        book.Current.Cards.RemoveAt(0);
        Assert.NotNull(LobbyChecks.EntryError(book,Op.Bot,""));
    }
    [Fact] public void OnlyCurrentLegalChoiceCanBeSubmitted() {
        var pick=new Command{Kind=Kind.Choose,Request=9,Target=13};
        var shown=new View{Phase="target",Version=4,Legal={pick}};
        var latest=shown.Clone();
        Assert.True(BattleChecks.CanSubmit(shown,latest,false,false,pick));
        Assert.False(BattleChecks.CanSubmit(shown,latest,true,false,pick));
        Assert.False(BattleChecks.CanSubmit(shown,latest,false,true,pick));
        var stale=pick.Clone();stale.Request--;
        Assert.False(BattleChecks.CanSubmit(shown,latest,false,false,stale));
        Assert.Null(BattleChecks.Target(shown.Legal,12));
        Assert.Same(pick,BattleChecks.Target(BattleChecks.Moves(shown,Kind.Choose),13));
        latest.Version++;
        Assert.False(BattleChecks.CanSubmit(shown,latest,false,false,pick));
    }
    [Fact] public void ConcedeIsAvailableOffTurnButNeverAfterGameOver() {
        var cmd=new Command{Kind=Kind.Concede};
        var v=new View{Phase="main",Actor=1,Side=0};
        Assert.True(BattleChecks.CanSubmit(v,v,false,false,cmd));
        Assert.False(BattleChecks.CanSubmit(null,null,false,false,cmd));
        Assert.False(BattleChecks.CanSubmit(v,v,false,false,new Command{Kind=Kind.End}));
        v.Phase="over";
        Assert.False(BattleChecks.CanSubmit(v,v,false,false,cmd));
    }
    [Fact] public void PresetsAreLegal() {
        var book=new DeckBook(source,source.Defaults());
        Assert.Equal(673,source.Roster.Rules.Count);
        Assert.Equal(11,book.Decks.Count);
        Assert.All(book.Decks,d=>Assert.True(d.Playable(book)));
    }
    [Fact] public void CopyLimitsAndFaction() {
        var d=new Deck("test",1,[]);
        var book=new DeckBook(source,source.Defaults());
        var first=book.Cards[1000401];
        Assert.True(d.Add(first,book)); Assert.True(d.Add(first,book)); Assert.False(d.Add(first,book));
        Assert.False(d.Add(source.Cards.First(c=>c.Faction==2),book));
        d.Copy().Cards.Clear(); Assert.Equal(2,d.Cards.Count);
        Assert.True(d.Add(book.Cards[1001147],book));
        Assert.False(d.Add(book.Cards[1001147],book));
        Assert.False(d.Add(book.Cards[9101],book));
        Assert.False(d.Add(book.Cards[9008],book));
    }
    [Fact] public void AccountDecksRespectOwnedCopiesAndLocalPlayIsSeparate() {
        var local=source.Defaults();
        var book=new DeckBook(source,local);
        var cloud=source.Defaults();
        var owned=cloud[0].Cards.Distinct().ToDictionary(id=>id,_=>2);
        book.ApplyProfile(new Profile("test",0,owned,[],cloud));
        var card=book.Cards[cloud[0].Cards[0]];
        owned[card.Id]=1;
        Assert.NotNull(LobbyChecks.EntryError(book,Op.Bot,""));
        cloud[0].Cards.Remove(card.Id);
        Assert.False(cloud[0].Add(card,book));
        book.UseLocal();
        Assert.Null(LobbyChecks.EntryError(book,Op.Bot,""));
        Assert.Equal(2,book.Owned(card.Id));
    }
    [Fact] public void RejectInvalidFilesButAllowIncompleteDrafts() {
        string path=Path.GetTempFileName();
        try {
            var decks=source.Defaults();decks[0].Cards[0]=89999;
            DeckStore.Save(path,decks);
            Assert.Throws<InvalidDataException>(()=>DeckStore.Load(path,source));
            decks[0].Cards.Clear();
            DeckStore.Save(path,decks);
            var loaded=DeckStore.Load(path,source);
            Assert.Empty(loaded[0].Cards);
            Assert.Equal(11,loaded[^1].Faction);
        } finally {File.Delete(path);}
    }
    [Fact] public void ReconnectAndSkipDiscardOldAnimations() {
        var t=new Timeline();
        t.Accept(new Reply {View=new View {Version=1}});
        t.Accept(new Reply {Token="resume",View=new View {Version=5}});
        Assert.Equal(5,t.Next(false,false)!.Version);
        t.Accept(new Reply{View=new View{Version=6}});t.Accept(new Reply{View=new View{Version=7}});
        Assert.Null(t.Next(true,false));
        Assert.Equal(7,t.Next(true,true)!.Version); Assert.False(t.Waiting);
    }
}
