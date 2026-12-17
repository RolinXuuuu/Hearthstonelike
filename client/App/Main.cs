using Ember.Model;
using Ember.Presentation;
using Ember.Network;
using Ember.Precheck;
using Ember.Storage;
using Ember.UI;
using Ember.Wire;
using Godot;

namespace Ember;

public partial class Main : Control
{
    MatchController match=null!;
    readonly LaunchOptions launch=new();
    DeckBook book=null!;
    string deckPath="";
    UiPages pages=null!;
    UiDialogs dialogs=null!;
    HomePage home=null!;
    LobbyPage lobby=null!;
    BattlePage battle=null!;
    SettingsDialog settings=null!;
    PlayerHub player=null!;
    Showcase? demo;

    public override void _Ready() {
        GetTree().AutoAcceptQuit=false;
        var source=Catalogue.BuiltIn;
        var local=DeckStore.Open(ProjectSettings.GlobalizePath("user://hearthstonelike.decks.json"),source);
        deckPath=local.Path;
        book=new DeckBook(source,local.Decks);
        if(launch.Hero is {} key) {
            int index=int.TryParse(key,out var id)?book.Decks.ToList().FindIndex(d=>d.Faction==id && d.Playable(book)):-1;
            if(index<0) {
                GD.PushError($"找不到可用的职业套牌：{key}");
                Shutdown(2);return;
            }
            book.Cycle(index);
        } else if(launch.Second)book.Cycle(1);
        var assets=new UiAssets();
        assets.Illustrations.Configure(source.Cards);
        var table=new Tabletop(new Studio(),this);
        var audio=new SoundPlayer(this,launch.FastForward);
        var prefs=new ViewPreferences(audio);
        pages=new UiPages(this,table);
        var ui=new UiCanvas(new UiTheme(this),assets,table,audio,()=>pages.Stage);
        dialogs=new UiDialogs(ui);
        var prints=new CardRenderer(this,ui);
        var inspector=new CardInspector(ui,prints,pages,dialogs);
        pages.Closing+=inspector.HidePreview;
        pages.Closing+=inspector.CloseInspection;
        pages.Closing+=dialogs.CloseModal;
        dialogs.Opening+=inspector.HidePreview;
        settings=new SettingsDialog(ui,pages,dialogs,prefs,launch.Server,launch.PlayerServer,()=>book.Account!=null);
        if(!launch.Benchmark)settings.LoadDisplay();
        player=new PlayerHub(ui,pages,dialogs,prints,inspector,book,settings,()=>home.Show());
        match=new MatchController(book,player,()=>new Session());
        player.SignedOut+=match.Stop;
        lobby=new LobbyPage(ui,pages,dialogs,match.Join,match.Back);
        var editor=new DeckEditor(ui,pages,dialogs,prints,inspector,book,()=>home.Show(),Store);
        home=new HomePage(ui,pages,prints,inspector,book,editor.Edit,lobby.RoomOptions,settings.Show,()=>match.Join(Op.Bot),player);
        battle=new BattlePage(ui,pages,dialogs,prints,inspector,prefs,book.Cards,()=>match.Ready(battle.Busy),Submit,match.Back,
            result=>match.Repeat(result,battle.Busy));
        match.Cleared+=battle.Reset;
        match.Accepted+=battle.Accept;
        match.Waiting+=lobby.Waiting;
        match.Home+=home.Show;
        match.Stored+=player.Stored;
        match.Notice+=text=>pages.Notify(text);
        home.Show();
        if(launch.Scene=="showcase")demo=new Showcase(match.Preview,launch.Benchmark,launch.Screens);
        if(local.Notice!="") pages.Notify(local.Notice);
        if(launch.Scene=="builder") editor.Edit();
        if(launch.Scene is "play" or "field" || launch.Autoplay) match.Join(Op.Bot);
    }

    void Store(Deck? original,Deck? draft) {
        if(book.Account!=null) {player.Save(original,draft);return;}
        try {
            book.SaveLocal(original,draft,items=>DeckStore.Save(deckPath,items));
            home.Show();
        } catch(Exception e) when(e is IOException or UnauthorizedAccessException) {
            pages.Notify("保存失败，请检查目录权限");
        }
    }
    void Submit(Command command)=>match.Submit(command,battle.Busy);
    public override void _ExitTree(){match?.Stop();player?.Dispose();}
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
        // Stopped Ogg playbacks are released by the mixer after the nodes exit.
        // Keep this callback independent of Main and its viewports.
        tree.CreateTimer(.10,ignoreTimeScale:true).Timeout+=Finish;
        void Finish() {
            GC.Collect();
            GC.WaitForPendingFinalizers();
            tree.Quit(code);
        }
    }
    public override void _Process(double delta) {
        bool skip=Input.IsKeyPressed(Key.Space)||launch.FastForward;
        var frame=match.Tick(battle.Busy,skip,out var fastForward);
        if(frame!=null)battle.Show(frame,fastForward);
        battle.Tick(delta,skip,match.Timeline.Pending);
        demo?.Tick(this,delta,battle.Busy);
        launch.Tick(this,delta,match.Timeline,frame!=null,match.Busy||battle.Busy,pages.Page,Submit);
    }
    public override void _Input(InputEvent e) {
        if(demo!=null && e is InputEventKey {Keycode:Key.Escape,Pressed:true,Echo:false}){
            demo=null;match.Back();return;
        }
        if(player.Busy || (match.Busy && pages.Page=="home")) {GetViewport().SetInputAsHandled();return;}
        if(e is InputEventKey{Keycode:Key.Escape,Pressed:true,Echo:false}) {
            if(dialogs.ModalOpen) dialogs.CloseModal();
            else if(pages.Page=="board") battle.CancelSelection();
            else if(pages.Page is "builder" or "collection" or "shop" or "history") home.Show();
            else if(pages.Page=="home") settings.Show();
        } else if(pages.Page=="board" && !dialogs.ModalOpen && e is InputEventMouse mouse) {
            if(pages.Selecting && e is InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true})
                GetViewport().SetInputAsHandled();
            battle.Handle(mouse,GetGlobalTransformWithCanvas().AffineInverse()*mouse.Position);
        }
    }
}
