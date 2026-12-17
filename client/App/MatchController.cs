using Ember.Model;
using Ember.Network;
using Ember.Precheck;
using Ember.Presentation;
using Ember.Wire;

namespace Ember;

internal interface IMatchAdmission
{
    bool Busy { get; }
    string Endpoint { get; }
    void Enter(Op op,string room,Deck selected,Action<string> accept,Action<string> reject);
}

internal enum MatchStage { Home, Authorizing, Connecting, Waiting, Playing, Recovering, Settling, Finished }

// Admission and transport callbacks belong to one attempt. They can arrive after
// Back or a retry. Only a current session can feed the presentation timeline.
internal sealed class MatchController(DeckBook book,IMatchAdmission admission,Func<IMatchSession> connect)
{
    IMatchSession? session;
    Op? mode;
    int generation;
    bool rematch,resync;
    string stored="";
    public Timeline Timeline {get;}=new();
    public MatchStage Stage {get;private set;}=MatchStage.Home;
    public bool Busy=>Stage is MatchStage.Authorizing or MatchStage.Connecting or MatchStage.Recovering ||
                      session?.Busy==true;
    public event Action? Cleared;
    public event Action? Home;
    public event Action<Reply>? Accepted;
    public event Action<string>? Waiting;
    public event Action<string>? Stored;
    public event Action<string>? Notice;

    public void Join(Op op,string room="") {
        if(Stage==MatchStage.Home)Open(op,room,false);
    }
    public void Repeat(View result,bool animating) {
        if(Stage==MatchStage.Finished && BattleChecks.CanRepeat(mode,Timeline.Shown,result,
           Timeline.Waiting||animating||Busy))Open(Op.Bot,"",true);
    }
    void Open(Op op,string room,bool repeat) {
        if(Busy || admission.Busy)return;
        if(LobbyChecks.EntryError(book,op,room) is {} error) {Notice?.Invoke(error);return;}
        var selected=book.Current.Copy();
        var endpoint=admission.Endpoint;
        var attempt=++generation;
        Stage=MatchStage.Authorizing;
        rematch=repeat;
        bool Pending()=>generation==attempt && Stage==MatchStage.Authorizing;
        admission.Enter(op,room,selected,ticket=>{
            if(!Pending())return;
            Disconnect();
            mode=op;
            Stage=MatchStage.Connecting;
            if(!repeat)ClearTable();
            Notice?.Invoke(repeat?"正在准备下一局…":"连接中…");
            var next=connect();
            session=next;
            next.Received+=reply=>{
                if(generation==attempt && session==next)Accept(reply);
            };
            next.Status+=message=>{
                if(generation!=attempt || session!=next)return;
                if(next.Busy)Stage=MatchStage.Recovering;
                else if(rematch) {
                    Disconnect();
                    rematch=false;
                    Stage=MatchStage.Finished;
                } else Back();
                Notice?.Invoke(message);
            };
            next.Start(endpoint,op,selected,room,ticket);
        },message=>{
            if(!Pending())return;
            rematch=false;
            Stage=repeat?MatchStage.Finished:MatchStage.Home;
            if(message!="")Notice?.Invoke(message);
        });
    }

    void Accept(Reply reply) {
        if(rematch) {rematch=false;ClearTable();}
        if(reply.Settlement==Settlement.Stored && reply.MatchId!=stored) {
            stored=reply.MatchId;
            Stored?.Invoke(stored);
        }
        Accepted?.Invoke(reply);
        if(reply.View==null) {
            Stage=MatchStage.Waiting;
            Waiting?.Invoke(reply.Room);
            return;
        }
        Stage=reply.View.Phase switch {
            ViewPhase.Settling=>MatchStage.Settling, ViewPhase.Over=>MatchStage.Finished, _=>MatchStage.Playing
        };
        if(Timeline.Accept(reply))resync=true;
    }
    // Offline animation fixtures can never submit commands or enter a room.
    public void Preview(Reply reply) {
        if(session!=null || mode!=null || Busy)return;
        if(reply.View!=null) {
            Accepted?.Invoke(reply);
            if(Timeline.Accept(reply))resync=true;
        }
    }
    public bool Ready(bool animating)=>Stage==MatchStage.Playing &&
        BattleChecks.Ready(Timeline.Shown,session?.Latest,Timeline.Waiting||animating,Busy);
    public void Submit(Command command,bool animating) {
        if(Stage==MatchStage.Playing && session!=null &&
           BattleChecks.CanSubmit(Timeline.Shown,session.Latest,Timeline.Waiting||animating,Busy,command))
            session.Submit(command);
    }
    public View? Tick(bool animating,bool skip,out bool fastForward) {
        session?.Tick();
        fastForward=skip||resync;
        var frame=Timeline.Next(animating,fastForward);
        if(frame!=null)resync=false;
        return frame;
    }
    void Disconnect() {
        var old=session;
        session=null;
        old?.Reset();
    }
    void ClearTable() {
        stored="";
        resync=false;
        Timeline.Reset();
        Cleared?.Invoke();
    }
    public void Stop() {
        generation++;
        mode=null;
        rematch=false;
        Stage=MatchStage.Home;
        Disconnect();
    }
    public void Back() {
        Stop();
        ClearTable();
        Home?.Invoke();
    }
}
