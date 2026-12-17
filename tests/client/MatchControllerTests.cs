using Ember;
using Ember.Model;
using Ember.Network;
using Ember.Wire;
using Xunit;

public class MatchControllerTests
{
    sealed class Admissions : IMatchAdmission
    {
        public bool Busy {get;set;}
        public string Endpoint {get;set;}="ws://localhost";
        public readonly List<(Deck Deck,Action<string> Accept,Action<string> Reject)> Requests=[];
        public void Enter(Op op,string room,Deck selected,Action<string> accept,Action<string> reject)
            =>Requests.Add((selected,accept,reject));
    }
    sealed class Transport : IMatchSession
    {
        public View? Latest {get;private set;}
        public bool Busy {get;private set;}
        public bool Closed {get;private set;}
        public string Address {get;private set;}="";
        public Deck Deck {get;private set;}=null!;
        public List<Command> Sent {get;}=[];
        public event Action<Reply>? Received;
        public event Action<string>? Status;
        public void Start(string url,Op mode,Deck deck,string code,string ticket) {
            Address=url;Deck=deck;Busy=true;
        }
        public void Submit(Command command){Sent.Add(command);Busy=true;}
        public void Tick(){}
        public void Reset(){Closed=true;Busy=false;}
        public void Receive(Reply reply){Busy=false;Latest=reply.View;Received?.Invoke(reply);}
        public void Report(bool recovering){Busy=recovering;Status?.Invoke("network");}
    }

    readonly Admissions admission=new();
    readonly List<Transport> connections=[];
    readonly DeckBook book=new(Catalogue.BuiltIn,Catalogue.BuiltIn.Defaults());
    readonly MatchController match;
    public MatchControllerTests() {
        match=new MatchController(book,admission,()=>{
            var next=new Transport();
            connections.Add(next);
            return next;
        });
    }
    static Reply At(ViewPhase phase,int version=1,string id="a")=>new() {
        Room="123456",MatchId=id,View=new View {Version=version,Phase=phase,Winner=-1}
    };
    View Show(Transport transport,Reply reply) {
        transport.Receive(reply);
        return Assert.IsType<View>(match.Tick(false,false,out _));
    }

    [Fact] public void LateTicketsAndDuplicateCallbacksCannotOpenRooms() {
        match.Join(Op.Bot);
        match.Join(Op.Bot);
        var old=Assert.Single(admission.Requests);
        match.Back();
        match.Join(Op.Create);
        var current=admission.Requests[1];
        old.Accept("expired");
        old.Reject("late");
        Assert.Empty(connections);
        Assert.Equal(MatchStage.Authorizing,match.Stage);
        int selected=book.Current.Faction;
        book.Cycle(1);
        admission.Endpoint="ws://different";
        current.Accept("ok");
        current.Accept("duplicate");
        var transport=Assert.Single(connections);
        Assert.Equal("ws://localhost",transport.Address);
        Assert.Equal(selected,transport.Deck.Faction);
        Assert.Empty(transport.Sent);
        transport.Receive(new Reply{Room="123456"});
        Assert.Equal(MatchStage.Waiting,match.Stage);
        Assert.False(match.Ready(false));
        match.Back();
        Assert.True(transport.Closed);
        transport.Receive(At(ViewPhase.Main));
        Assert.Equal(MatchStage.Home,match.Stage);
        Assert.False(match.Timeline.Waiting);
    }

    [Fact] public void OnlyDisplayedLegalActionCanBeSentOnceAcrossRecoveryAndSettlement() {
        var cmd=new Command{Kind=Kind.End};
        match.Join(Op.Join,"123456");
        admission.Requests[0].Accept("ticket");
        var net=Assert.Single(connections);
        var initial=At(ViewPhase.Main);
        initial.View.Legal.Add(cmd);
        net.Receive(initial);
        match.Submit(cmd,false);
        Assert.Empty(net.Sent);
        match.Tick(false,false,out _);
        match.Submit(new Command{Kind=Kind.Attack},false);
        match.Submit(cmd,true);
        Assert.Empty(net.Sent);
        match.Submit(cmd,false);
        match.Submit(cmd,false);
        Assert.Single(net.Sent);
        net.Report(true);
        Assert.Equal(MatchStage.Recovering,match.Stage);
        Assert.False(match.Ready(false));
        var pending=At(ViewPhase.Settling,2);
        pending.Token="rotated";pending.Settlement=Settlement.Pending;
        Show(net,pending);
        Assert.Equal(MatchStage.Settling,match.Stage);
        match.Submit(new Command{Kind=Kind.Concede},false);
        Assert.Single(net.Sent);
        int stored=0;
        match.Stored+=id=>{Assert.Equal("a",id);stored++;};
        var end=At(ViewPhase.Over,2);
        end.Settlement=Settlement.Stored;
        Show(net,end);
        Show(net,end);
        Assert.Equal(1,stored);
        Assert.Equal(MatchStage.Finished,match.Stage);
        match.Repeat(end.View,false);
        Assert.Single(admission.Requests);
    }

    [Fact] public void FailedRematchesKeepFinalTableAndOldPacketsCannotReplaceTheNewOne() {
        match.Join(Op.Bot);
        admission.Requests[0].Accept("");
        var old=connections[0];
        var result=Show(old,At(ViewPhase.Over,5));
        match.Repeat(result,false);
        match.Repeat(result,false);
        Assert.Equal(2,admission.Requests.Count);
        admission.Requests[1].Reject("ticket failure");
        Assert.Same(result,match.Timeline.Shown);
        match.Repeat(result,false);
        admission.Requests[2].Accept("");
        Assert.True(old.Closed);
        connections[1].Report(false);
        Assert.Equal(MatchStage.Finished,match.Stage);
        Assert.Same(result,match.Timeline.Shown);
        match.Repeat(result,false);
        match.Repeat(result,false);
        Assert.Equal(4,admission.Requests.Count);
        admission.Requests[3].Accept("");
        var fresh=Show(connections[2],At(ViewPhase.Mulligan,0,"b"));
        old.Receive(At(ViewPhase.Over,6));
        connections[1].Report(false);
        match.Repeat(result,false);
        Assert.Equal(MatchStage.Playing,match.Stage);
        Assert.Same(fresh,match.Timeline.Shown);
        Assert.False(match.Timeline.Waiting);
        Assert.Equal(3,connections.Count);
    }
}
