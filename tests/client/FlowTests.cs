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
        var r=new Reply{View=new View{Version=1,Phase=ViewPhase.Mulligan,Legal={mask}}};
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
        var shown=new View{Phase=ViewPhase.Target,Version=4,Legal={pick}};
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
        var v=new View{Phase=ViewPhase.Main,Actor=1,Side=0};
        Assert.True(BattleChecks.CanSubmit(v,v,false,false,cmd));
        Assert.False(BattleChecks.CanSubmit(null,null,false,false,cmd));
        Assert.False(BattleChecks.CanSubmit(v,v,false,false,new Command{Kind=Kind.End}));
        v.Phase=ViewPhase.Over;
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
    [Fact] public void ConnectionBroadcastPreservesFocusButAnyRuleChangeInvalidatesIt() {
        var old=new View{Version=8,Phase=ViewPhase.Main,Side=1,RemainingMs=5200,
            Players={new Player{Connected=true},new Player{Connected=true}},
            Events={new Event{Type=EventType.Summon}},Legal={new Command{Kind=Kind.End}}};
        var now=old.Clone();
        now.Events.Clear();
        now.Players[0].Connected=false;
        now.RemainingMs=3000;
        Assert.True(BattleChecks.ConnectionOnly(old,now));
        Assert.True(old.Players[0].Connected);
        Assert.Single(old.Events);
        Assert.Equal(5200,old.RemainingMs);
        foreach(Action<View> change in new Action<View>[]{
            v=>v.Phase=ViewPhase.Settling,v=>v.Actor=1,v=>v.Side=0,v=>v.Version++,
            v=>v.Legal.Clear(),v=>v.Players[1].Hp--,v=>v.Events.Add(new Event{Type=EventType.Damage})
        }) {
            var other=now.Clone();change(other);
            Assert.False(BattleChecks.ConnectionOnly(old,other));
        }
    }
    [Fact] public void TerminalCommitFreezesBothSeatsEvenBeforeAcknowledgement() {
        var cmd=new Command{Kind=Kind.Concede};
        var live=new View{Version=9,Phase=ViewPhase.Main};
        var waiting=live.Clone();waiting.Phase=ViewPhase.Settling;
        var flight=new InFlight();
        flight.Sent(new Request{Seq=4,Command=cmd});
        Assert.Null(flight.Accept(new Reply{Ack=3,Settlement=Settlement.Pending,View=waiting}));
        Assert.Null(flight.Pending);
        Assert.False(BattleChecks.CanSubmit(live,waiting,false,false,cmd));
        Assert.False(BattleChecks.CanSubmit(waiting,waiting,false,false,cmd));
        Assert.False(BattleChecks.CanSubmit(live,live,false,false,new Command{Kind=Kind.Concede,Target=2}));
        var done=waiting.Clone();done.Phase=ViewPhase.Over;
        Assert.False(BattleChecks.ConnectionOnly(waiting,done));
    }
    [Fact] public void RecoveryFileIsUsedForTheNextEditAndRestart() {
        string path=Path.GetTempFileName();
        try {
            File.WriteAllText(path,"{");
            var opened=DeckStore.Open(path,source);
            Assert.Equal(path+".recovered",opened.Path);
            var book=new DeckBook(source,opened.Decks);
            book.SaveLocal(book.Current,book.Current.Copy() with{Name="恢复后编辑"},list=>DeckStore.Save(opened.Path,list));
            var next=DeckStore.Open(path,source);
            Assert.Equal(opened.Path,next.Path);
            Assert.Equal("恢复后编辑",next.Decks[0].Name);
            Assert.Equal("{",File.ReadAllText(path));
            File.Delete(path);
            Assert.Equal("恢复后编辑",DeckStore.Open(path,source).Decks[0].Name);
            DeckStore.Save(path,source.Defaults());
            var repaired=DeckStore.Open(path,source);
            Assert.Equal(path,repaired.Path);
            Assert.Equal("",repaired.Notice);
            Assert.NotEqual("恢复后编辑",repaired.Decks[0].Name);
        } finally {File.Delete(path);File.Delete(path+".recovered");File.Delete(path+".recovered.new");}
    }
    [Fact] public void FeedPinsRoomSeatContentAndVersionUntilNextAdmission() {
        var first=new Reply{Room="123456",Token="host",Content="rules",RosterVersion=source.RosterVersion,
            CatalogueVersion=source.CatalogueVersion};
        first.Faces.Add(source.Cards.Select(c=>new Face{Id=c.Id}));
        var feed=new MatchFeed(source);
        var wrong=first.Clone();wrong.CatalogueVersion="old";
        Assert.False(feed.Accept(wrong,true));
        wrong=first.Clone();wrong.Faces[0].Id=wrong.Faces[1].Id;
        Assert.False(feed.Accept(wrong,true));
        Assert.True(feed.Accept(first,true));
        var move=first.Clone();move.Faces.Clear();move.Token="";move.MatchId="game";
        move.View=new View{Version=6,Phase=ViewPhase.Main,Players={new Player(),new Player()}};
        Assert.True(feed.Accept(move,true));
        foreach(Action<Reply> change in new Action<Reply>[] {
            r=>r.Content="other",r=>r.Room="other",r=>r.RosterVersion="other",r=>r.MatchId="late",
            r=>r.View.Side=1,r=>r.View.Version=5,r=>r.View=null,r=>r.View.Phase=ViewPhase.Over,
            r=>r.View.Phase=(ViewPhase)999,r=>r.View.Phase=ViewPhase.Discover,
            r=>r.View.Events.Add(new Event{Type=(EventType)999}),
            r=>r.View.Players[1].Hand.Add(new HandSlot{Card=1}),r=>r.View.Players[1].Secrets.Add(1)
        }) {
            wrong=move.Clone();change(wrong);
            Assert.False(feed.Accept(wrong,true));
        }
        var pending=move.Clone();pending.View.Version++;pending.View.Phase=ViewPhase.Settling;
        pending.View.Winner=-1;pending.Settlement=Settlement.Pending;
        Assert.True(feed.Accept(pending,true));
        var done=pending.Clone();done.View.Phase=ViewPhase.Over;done.View.Winner=0;done.Settlement=Settlement.Stored;
        Assert.True(feed.Accept(done,true));
        Assert.False(feed.Accept(pending,true));
        done.View.Version++;
        Assert.False(feed.Accept(done,true));
        first.Room="901234";
        Assert.True(new MatchFeed(source).Accept(first,true));
    }
    [Fact] public void RelatedCardInspectionFollowsTheRoomAndResetsWithTheBoard() {
        var parent=source.Cards.First(c=>c.Links.Length>0);
        int target=parent.Links[0].Card;
        var book=new BattleCards(source.Cards.ToDictionary(c=>c.Id));
        var original=book[target];
        book.Accept(new Reply{Faces={new Face{Id=target,Name="房间衍生牌",Attack=17}}});
        var trail=new CardTrail(book.Index,book[parent.Id]);
        Assert.True(trail.Follow(target));
        Assert.Equal(17,trail.Current.Attack);
        Assert.Same(book[target],trail.Current);
        Assert.Same(original,source.Index.Find(target));
        book.Reset();
        Assert.Same(original,book.Index.Find(target));
    }
}
