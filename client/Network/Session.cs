using Ember.Model;
using Ember.Wire;
using Godot;
using Google.Protobuf;

namespace Ember.Network;

public sealed class Session
{
    WebSocketPeer? socket;
    string endpoint="", token="", room="";
    Request? opening;
    readonly InFlight inFlight=new();
    ulong ack;
    uint protocol;
    double retryAt, timeout, resumeUntil;
    public View? Latest { get; private set; }
    public bool Busy { get; private set; }
    public event Action<Reply>? Received;
    public event Action<string>? Status;
    public void Start(string url, Op mode, Deck deck, string code,string ticket="")
    {
        Reset();
        endpoint=url;
        protocol=ticket==""?1u:2u;
        opening=new Request{Protocol=protocol, Op=mode, Room=code,Ticket=ticket};
        if(protocol==1){opening.Faction=deck.Faction;opening.Deck.AddRange(deck.Cards);}
        Connect();
    }
    static double Now => Time.GetTicksMsec()/1000.0;
    void Connect()
    {
        Busy=true;
        timeout=Now+8;
        socket=new WebSocketPeer{InboundBufferSize=1024*256, OutboundBufferSize=65536};
        TlsOptions? tls=null;
        if(Uri.TryCreate(endpoint,UriKind.Absolute,out var target) && target==OnlineServer.Game) {
            var ca=new X509Certificate();
            if(ca.LoadFromString(OnlineServer.Certificate)!=Error.Ok) {Fail("无法加载服务器证书");return;}
            tls=TlsOptions.Client(ca);
        }
        if (socket.ConnectToUrl(endpoint,tls)!=Error.Ok) Fail("服务器地址无效");
    }
    public void Reset()
    {
        socket?.Close(); socket?.Dispose(); socket=null; opening=null;
        inFlight.Sent(null);
        Latest=null; ack=0; room=""; token=""; Busy=false; retryAt=0; timeout=0; resumeUntil=0;
    }
    void Fail(string text) { Reset(); Status?.Invoke(text); }
    public void Tick()
    {
        if(resumeUntil>0 && Now>=resumeUntil) {Fail("重连超时，座位已释放");return;}
        if (socket==null) {
            if(retryAt>0 && Now>=retryAt) { retryAt=0; Connect(); }
            return;
        }
        socket.Poll();
        if(socket.GetReadyState()==WebSocketPeer.State.Closed || (timeout>0 && Now>timeout)) {
            if(Latest?.Phase=="over") {socket.Dispose();socket=null;return;}
            if(token=="") { Fail("连接失败，请检查独立服地址"); return; }
            if(resumeUntil==0) resumeUntil=Now+90;
            socket.Dispose(); socket=null; Busy=true; retryAt=Now+1.2;
            opening=new Request{Protocol=protocol,Op=Op.Resume,Room=room,Token=token};
            Status?.Invoke("连接中断，正在重连"); return;
        }
        if(socket.GetReadyState()!=WebSocketPeer.State.Open) return;
        if(opening!=null) {socket.PutPacket(opening.ToByteArray());opening=null;}
        while(socket!=null && socket.GetAvailablePacketCount()>0) {
            Reply msg;
            try {msg=Reply.Parser.ParseFrom(socket.GetPacket());}
            catch(InvalidProtocolBufferException) { Fail("服务器响应无效");return; }
            var retry=inFlight.Accept(msg);
            Busy=inFlight.Pending!=null;
            if(!Busy) timeout=0;
            resumeUntil=0;
            if(msg.Error!="" && msg.View==null) {
                Fail(msg.Error switch {"NO_ROOM"=>"未找到房间", "ROOM_BUSY"=>"该房间已有对手", "DECK"=>"套牌已失效，请重新构筑",
                    "TICKET"=>"入场凭证失效，请检查服务器设置", "SELF_JOIN"=>"请使用另一个账号加入房间",
                    "ROOM_MODE"=>"房主和访客须使用相同的登录模式", "ACCOUNT_REQUIRED"=>"请先登录账号",
                    "SESSION"=>"座位已失效", "ROOM_EXPIRED"=>"等待已超时", _=>"对局中断："+msg.Error});return;
            }
            if(msg.Token!="") token=msg.Token;
            room=msg.Room; ack=msg.Ack; Latest=msg.View;
            Received?.Invoke(msg);
            if(retry!=null) Submit(retry);
        }
    }
    public void Submit(Command c)
    {
        if(Busy || Latest==null || socket==null || socket.GetReadyState()!=WebSocketPeer.State.Open) return;
        var packet=new Request {Protocol=protocol,Op=Op.Act,Seq=ack+1,Version=Latest.Version,Command=c};
        if(socket.PutPacket(packet.ToByteArray())==Error.Ok) { inFlight.Sent(packet);Busy=true;timeout=Now+8; }
    }
}
