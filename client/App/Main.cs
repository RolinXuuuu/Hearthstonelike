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

    public override void _Ready() {
        var source=Catalogue.Parse(Godot.FileAccess.GetFileAsString("res://cards.json"));
        deckPath=ProjectSettings.GlobalizePath("user://decks.json");
        string issue="";
        try {book=new DeckBook(source,DeckStore.Load(deckPath,source));}
        catch(Exception ex) when(ex is IOException or System.Text.Json.JsonException or InvalidDataException) {
            book=new DeckBook(source,source.Defaults());
            issue="套牌文件损坏，已切换到预组";
            deckPath+=".recovered";
        }
        if(launch.Second && book.Decks.Count>1) book.Selected=1;
        ui=new UiSkin(this,launch.Autoplay);
        settings=new SettingsDialog(ui,launch.Server);
        lobby=new LobbyPage(ui,Join,Back);
        var editor=new DeckEditor(ui,book,()=>home.Show(),Store);
        home=new HomePage(ui,book,editor.Edit,lobby.RoomOptions,settings.Show,()=>Join(Op.Bot));
        battle=new BattlePage(ui,book,ReadyForInput,Submit,Back);
        net.Status+=text=>{if(!net.Busy) Back();ui.Notify(text);};
        net.Received+=Receive;
        home.Show();
        if(issue!="") ui.Notify(issue);
        if(launch.Scene=="builder") editor.Edit();
        if(launch.Scene is "play" or "field" || launch.Autoplay) Join(Op.Bot);
    }

    void Store(List<Deck> items,int index) {
        try {
            DeckStore.Save(deckPath,items);
            book.Decks=items;book.Selected=index;
            home.Show();
        } catch(Exception e) when(e is IOException or UnauthorizedAccessException) {
            ui.Notify("保存失败，请检查目录权限");
        }
    }
    void Receive(Reply reply) {
        if(reply.Faces.Count!=0)
            book.Cards=reply.Faces.ToDictionary(f=>f.Id,f=>new Card(f.Id,f.Name,f.Faction,f.Kind,f.Cost,f.Attack,f.Health,f.Text,f.Art));
        if(reply.View==null) {lobby.Waiting(reply.Room);return;}
        battle.Accept(reply);
        timeline.Accept(reply);
    }
    void Join(Op op,string room="") {
        if(net.Busy) return;
        if(LobbyChecks.EntryError(book,op,room) is {} error) {ui.Notify(error);return;}
        timeline.Reset();battle.Reset();ui.Notify("连接中…");
        net.Start(settings.Endpoint,op,book.Current,room);
    }
    bool ReadyForInput()=>BattleChecks.Ready(timeline.Shown,net.Latest,timeline.Waiting,net.Busy);
    void Submit(Command cmd) {
        if(BattleChecks.CanSubmit(timeline.Shown,net.Latest,timeline.Waiting,net.Busy,cmd)) net.Submit(cmd);
    }
    void Back() {net.Reset();timeline.Reset();battle.Reset();home.Show();}
    public override void _ExitTree()=>net.Reset();
    public override void _Process(double delta) {
        net.Tick();
        bool skip=Input.IsKeyPressed(Key.Space)||launch.Autoplay;
        var frame=timeline.Next(delta,skip);
        if(frame!=null) battle.Show(frame,skip);
        battle.Tick(delta);
        launch.Tick(this,delta,timeline,frame!=null,net.Busy,ui.Page,Submit);
    }
    public override void _Input(InputEvent e) {
        if(e is InputEventKey{Keycode:Key.Escape,Pressed:true,Echo:false}) {
            if(ui.ModalOpen) ui.CloseModal();
            else if(ui.Page=="board") battle.CancelSelection();
            else if(ui.Page=="builder") home.Show();
            else if(ui.Page=="home") settings.Show();
        } else if(ui.Page=="board" && !ui.ModalOpen && e is InputEventMouse mouse) {
            battle.Handle(mouse,GetGlobalTransformWithCanvas().AffineInverse()*mouse.Position);
        }
    }
}
