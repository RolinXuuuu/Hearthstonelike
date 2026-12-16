using Ember.Model;
using Ember.Network;
using Ember.Precheck;
using Ember.Presentation;
using Ember.Storage;
using Ember.UI;
using Ember.Wire;
using Godot;

namespace Ember;

public partial class Main : Control
{
    readonly Session net=new();
    readonly Timeline timeline=new();
    readonly LaunchOptions launch=new();
    DeckBook book=null!;
    string deckPath="";
    UiSkin ui=null!;
    HomePage home=null!;
    LobbyPage lobby=null!;
    BattlePage battle=null!;
    SettingsDialog settings=null!;
    PlayerHub player=null!;
    Op? mode;
    bool restarting;
    Showcase? demo;

    public override void _Ready() {
        GetTree().AutoAcceptQuit=false;
        var source=Catalogue.BuiltIn;
        UiSkin.ConfigureClasses(source.Roster);
        deckPath=ProjectSettings.GlobalizePath("user://hearthstonelike.decks.json");
        string issue="";
        try {book=new DeckBook(source,DeckStore.Load(deckPath,source));}
        catch(Exception ex) when(ex is IOException or System.Text.Json.JsonException or InvalidDataException) {
            book=new DeckBook(source,source.Defaults());
            issue="套牌文件损坏，已切换到预组";
            deckPath+=".recovered";
        }
        if(launch.Hero is {} key) {
            int index=int.TryParse(key,out var id)?book.Decks.ToList().FindIndex(d=>d.Faction==id && d.Playable(book)):-1;
            if(index<0) {
                GD.PushError($"找不到可用的职业套牌：{key}");
                Shutdown(2);return;
            }
            book.Cycle(index);
        } else if(launch.Second)book.Cycle(1);
        ui=new UiSkin(this,launch.FastForward);
        ui.Illustrations.Configure(source.Cards);
        settings=new SettingsDialog(ui,launch.Server,launch.PlayerServer,()=>book.Account!=null);
        if(!launch.Benchmark)settings.LoadDisplay();
        player=new PlayerHub(ui,book,settings,()=>home.Show());
        lobby=new LobbyPage(ui,Join,Back);
        var editor=new DeckEditor(ui,book,()=>home.Show(),Store);
        home=new HomePage(ui,book,editor.Edit,lobby.RoomOptions,settings.Show,()=>Join(Op.Bot),player);
        battle=new BattlePage(ui,book.Cards,ReadyForInput,Submit,Back,RepeatPractice);
        net.Status+=text=>{
            if(!net.Busy) {
                if(restarting)restarting=false;
                else Back();
            }
            ui.Notify(text);
        };
        net.Received+=Receive;
        home.Show();
        if(launch.Scene=="showcase")demo=new Showcase(Receive,launch.Benchmark,launch.Screens);
        if(issue!="") ui.Notify(issue);
        if(launch.Scene=="builder") editor.Edit();
        if(launch.Scene is "play" or "field" || launch.Autoplay) Join(Op.Bot);
    }

    void Store(Deck? original,Deck? draft) {
        if(book.Account!=null) {player.Save(original,draft);return;}
        try {
            book.SaveLocal(original,draft,items=>DeckStore.Save(deckPath,items));
            home.Show();
        } catch(Exception e) when(e is IOException or UnauthorizedAccessException) {
            ui.Notify("保存失败，请检查目录权限");
        }
    }
    void Receive(Reply reply) {
        if(restarting) {
            restarting=false;
            timeline.Reset();battle.Reset();
        }
        battle.Accept(reply);
        if(reply.View==null) {lobby.Waiting(reply.Room);return;}
        if(timeline.Accept(reply))resync=true;
    }
    void RepeatPractice(View result) {
        if(!BattleChecks.CanRepeat(mode,timeline.Shown,result,timeline.Waiting||battle.Busy||restarting))return;
        OpenMatch(Op.Bot,"",true);
    }
    void Join(Op op,string room="")=>OpenMatch(op,room,false);
    void OpenMatch(Op op,string room,bool repeat) {
        if(net.Busy || player.Busy) return;
        if(LobbyChecks.EntryError(book,op,room) is {} error) {ui.Notify(error);return;}
        player.Enter(op,room,ticket=>{
            // Keep the finished table until the new seat is confirmed. A failed connection is retryable.
            mode=op;restarting=repeat;
            if(!repeat){timeline.Reset();battle.Reset();}
            ui.Notify(repeat?"正在准备下一局…":"连接中…");
            net.Start(settings.Endpoint,op,book.Current,room,ticket);
        });
    }
    bool resync;
    bool ReadyForInput()=>BattleChecks.Ready(timeline.Shown,net.Latest,timeline.Waiting||battle.Busy,net.Busy);
    void Submit(Command cmd) {
        if(BattleChecks.CanSubmit(timeline.Shown,net.Latest,timeline.Waiting||battle.Busy,net.Busy,cmd)) net.Submit(cmd);
    }
    void Back() {mode=null;restarting=false;net.Reset();timeline.Reset();battle.Reset();home.Show();}
    public override void _ExitTree(){net.Reset();player?.Dispose();}
    public override void _Notification(int what) {
        if(what==NotificationWMCloseRequest)Shutdown();
    }
    internal void Shutdown(int code=0) {
        if(IsQueuedForDeletion())return;
        SetProcess(false);SetProcessInput(false);
        var tree=GetTree();
        QueueFree();
        FinishAfterRelease(tree,code);
    }
    static void FinishAfterRelease(SceneTree tree,int code) {
        // Let the frame dispose the scene and its tweens before the renderer shuts down.
        // The callback must not hold a reference to Main or any of its viewports.
        tree.ProcessFrame+=Finish;
        void Finish() {
            tree.ProcessFrame-=Finish;
            GC.Collect();
            GC.WaitForPendingFinalizers();
            tree.Quit(code);
        }
    }
    public override void _Process(double delta) {
        net.Tick();
        bool skip=Input.IsKeyPressed(Key.Space)||launch.FastForward;
        var frame=timeline.Next(battle.Busy,skip||resync);
        if(frame!=null) {battle.Show(frame,skip||resync);resync=false;}
        battle.Tick(delta,skip,timeline.Pending);
        demo?.Tick(this,delta,battle.Busy);
        launch.Tick(this,delta,timeline,frame!=null,net.Busy||battle.Busy,ui.Page,Submit);
    }
    public override void _Input(InputEvent e) {
        if(demo!=null && e is InputEventKey {Keycode:Key.Escape,Pressed:true,Echo:false}){
            demo=null;Back();return;
        }
        if(player.Busy || (net.Busy && ui.Page=="home")) {GetViewport().SetInputAsHandled();return;}
        if(e is InputEventKey{Keycode:Key.Escape,Pressed:true,Echo:false}) {
            if(ui.ModalOpen) ui.CloseModal();
            else if(ui.Page=="board") battle.CancelSelection();
            else if(ui.Page is "builder" or "collection" or "shop" or "history") home.Show();
            else if(ui.Page=="home") settings.Show();
        } else if(ui.Page=="board" && !ui.ModalOpen && e is InputEventMouse mouse) {
            if(ui.Selecting && e is InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true})
                GetViewport().SetInputAsHandled();
            battle.Handle(mouse,GetGlobalTransformWithCanvas().AffineInverse()*mouse.Position);
        }
    }
}
