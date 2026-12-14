using Ember.Model;
using Ember.Network;
using Ember.Presentation;
using Ember.Wire;
using Godot;
using V=Godot.Vector2;

namespace Ember;

public partial class Main : Control
{
    readonly Session net=new();
    readonly Timeline timeline=new();
    Dictionary<int,Card> cards=new();
    List<Deck> decks=[];
    int selected;
    string endpoint="ws://127.0.0.1:9071", code="", page="", deckPath="";
    bool training,captured;
    Control stage=null!;
    Control? modal;
    Label? note,clock;
    double countdown,elapsed,autoWait;
    static readonly string[] Factions=["中立","烬日","澜庭"], Leaders=["","昼冕","朔月"];
    static readonly string[] Args=OS.GetCmdlineUserArgs();
    static string? Arg(string name)=>Args.FirstOrDefault(x=>x.StartsWith(name+"="))?[(name.Length+1)..];
    static string Role(Card c)=>c.Kind switch {"unit"=>"单位","secret"=>"伏线","relic"=>"遗物","power"=>"技能",_=>"法术"};

    public override void _Ready() {
        InitSkin();
        var source=Catalogue.Parse(Godot.FileAccess.GetFileAsString("res://cards.json"));
        cards=source.Cards.ToDictionary(c=>c.Id);
        deckPath=ProjectSettings.GlobalizePath("user://decks.json");
        string issue="";
        try {decks=DeckStore.Load(deckPath,source);}
        catch(Exception ex) when(ex is IOException or System.Text.Json.JsonException or InvalidDataException) {
            decks=source.Defaults();issue="套牌文件损坏，已切换到预组";deckPath+=".recovered";
        }
        endpoint=Arg("--server")??endpoint;
        net.Status+=text=>{if(!net.Busy) {timeline.Reset();Home();}Notify(text);};
        net.Received+=reply=>{
            if(reply.Faces.Count!=0) cards=reply.Faces.ToDictionary(f=>f.Id,f=>new Card(f.Id,f.Name,f.Faction,f.Kind,f.Cost,f.Attack,f.Health,f.Text,f.Art));
            code=reply.Room;training=reply.Training;
            if(reply.View==null) {Waiting();return;}
            countdown=reply.View.RemainingMs/1000.0;
            if(reply.Token!="") {previous=null;history.Clear();}
            timeline.Accept(reply);
        };
        if(Args.Contains("--second") && decks.Count>1) selected=1;
        Home();if(issue!="")Notify(issue);
        if(Arg("--scene")=="builder") Edit();
        if(Arg("--scene") is "play" or "field" || Args.Contains("--autoplay")) Join(Op.Bot);
    }
    public override void _ExitTree()=>net.Reset();
    public override void _Process(double delta) {
        elapsed+=delta;net.Tick();
        bool auto=Args.Contains("--autoplay"),field=Arg("--scene")=="field";
        var v=timeline.Next(delta,Input.IsKeyPressed(Key.Space)||auto);
        if(v!=null) {Board(v);autoWait=field?.38:.065;}
        countdown=Math.Max(0,countdown-delta);
        if(IsInstanceValid(clock)) {
            clock!.Text=$"{(int)Math.Ceiling(countdown)}";
            clock.AddThemeColorOverride("font_color",countdown<=10?Coral:Ivory);
        }
        autoWait-=delta;
        if((auto || (field && timeline.Shown?.Version<22)) && autoWait<=0 && !net.Busy && !timeline.Waiting && timeline.Shown is {} playing) {
            if(playing.Phase=="over") {GD.Print($"match complete {playing.Version} steps");GetTree().Quit();}
            else if(playing.Legal.Count>0) net.Submit(playing.Legal[0]);
        }
        if(Arg("--capture") is string file && !captured && elapsed>1.5 && (Arg("--scene")!="play" || page=="board") &&
           (!field || (timeline.Shown?.Version>=22 && !timeline.Waiting && autoWait<=-.25))) {
            captured=true;GetViewport().GetTexture().GetImage().SavePng(file);GetTree().Quit();
        }
        if((auto || Arg("--capture")!=null) && elapsed>50) GetTree().Quit(2);
    }
    void Screen(string name) {
        if(name!="board"){ClearFocus();targets.Clear();hand.Clear();previous=null;}
        if(stage!=null){stage.Visible=false;stage.QueueFree();}
        page=name;note=null;clock=null;preview=null;previewOwner=null;modal=null;focus=null;
        stage=new Control{Size=new(1600,900)};AddChild(stage);
        bool hall=name is "home" or "waiting";
        var bg=Art(hall||name=="board"?"World/coast":"World/ruins",0,0,1600,900);
        var material=new ShaderMaterial{Shader=GD.Load<Shader>("res://Art/shade.gdshader")};
        material.SetShaderParameter("hall",hall);bg.Material=material;
        if(name!="board")stage.CreateTween().TweenProperty(stage,"modulate:a",1,.18).From(.26f);
    }
    void Notify(string text){if(IsInstanceValid(note))note!.Text=text;}
    void Join(Op op,string room="") {
        if(net.Busy)return;
        var d=decks[selected];
        if(!d.Valid(cards)){Notify("套牌不完整，请先编辑");return;}
        if(op==Op.Join && (room.Length!=6 || !room.All(char.IsAsciiDigit))){Notify("请输入六位房间码");return;}
        timeline.Reset();history.Clear();previous=null;mulligan=0;Notify("连接中…");net.Start(endpoint,op,d,room);
    }
    void Back(){net.Reset();timeline.Reset();Home();}
    void CloseModal(){if(IsInstanceValid(modal)){modal!.Hide();modal.QueueFree();}modal=null;}
    Control Dialog(string title,float width,float height) {
        HidePreview();ClearFocus();CloseModal();
        modal=RectAt(0,0,1600,900,new Color("100918b8"));modal.MouseFilter=MouseFilterEnum.Stop;modal.ZIndex=65;
        var frame=Group(800-width/2,450-height/2,width,height,modal);
        Shadow(0,0,width,height,frame);Plate(0,0,width,height,new Color("302135"),frame,34,10);
        Text(title,50,27,width-100,54,37,Gold,frame,face:titleFont,outline:3);
        Tool("x","关闭",width-57,12,45,CloseModal,frame);
        frame.CreateTween().TweenProperty(frame,"scale",V.One,.2).From(V.One*.87f).SetTrans(Tween.TransitionType.Back).SetEase(Tween.EaseType.Out);
        Sound("modalwindow_swoosh_enter");return frame;
    }
    void Confirm(string title,string label,Action confirm) {
        var frame=Dialog(title,536,213);
        Btn("取消",60,109,193,63,CloseModal,parent:frame);
        Btn(label,281,109,193,63,()=>{CloseModal();confirm();},true,parent:frame);
    }
    void Home() {
        Screen("home");var deck=decks[selected];bool sun=deck.Faction==1;
        var hero=Art(sun?"World/dawn":"World/tide",sun?-65:-109,sun?-115:-63,sun?1016:1046,sun?1278:1180);
        hero.PivotOffset=new(hero.Size.X*.5f,hero.Size.Y*.5f);
        var breathe=hero.CreateTween().SetLoops().SetTrans(Tween.TransitionType.Sine).SetEase(Tween.EaseType.InOut);
        breathe.TweenProperty(hero,"position:y",hero.Position.Y-10,3.6);breathe.TweenProperty(hero,"position:y",hero.Position.Y,3.6);
        var title=Text("星潮纪",807,74,694,176,125,Gold,face:titleFont,outline:14);
        title.AddThemeConstantOverride("shadow_offset_y",9);
        Text("EMBERFALL",904,232,500,52,30,Ivory,face:digits,outline:6);
        Tool("settings","设置",1502,32,61,Settings);
        Tool("book-open","套牌构筑",38,32,66,Edit);
        var picker=Hit(948,343,415,116,Edit);picker.TooltipText="编辑套牌";
        Shadow(0,0,415,116,picker);Plate(0,0,415,116,Ink,picker,24,6);
        Art(sun?"UI/sun":"UI/moon",8,5,106,106,picker);
        Text(deck.Name,122,14,265,44,Math.Min(26,246/Math.Max(1,deck.Name.Length)),Ivory,picker,HorizontalAlignment.Left,bold);
        Text($"{Factions[deck.Faction]} · {deck.Cards.Count} / 30",122,60,216,37,19,Gold,picker,HorizontalAlignment.Left);
        Icon("pencil",354,63,22,picker,Dim);
        Tool("chevron-left","上一套",861,369,63,()=>Cycle(-1));Tool("chevron-right","下一套",1387,369,63,()=>Cycle(1));
        Btn("挑战陪练",933,497,446,92,()=>Join(Op.Bot),true,32,icon:"swords");
        Btn("好友对战",933,610,446,78,RoomOptions,false,27,icon:"users");
        Btn("套牌构筑",933,706,446,78,Edit,false,27,icon:"book-open");
        note=Text(deck.Valid(cards)?"":"套牌不完整，请先编辑",833,803,646,47,21,Coral,face:bold,outline:4);
        Art(sun?"UI/solar":"UI/lunar",0,748,158,123);
        Text(Leaders[deck.Faction],176,745,235,83,52,Ivory,align:HorizontalAlignment.Left,face:titleFont,outline:8);
        Text(Factions[deck.Faction],181,812,235,43,22,Gold,align:HorizontalAlignment.Left,face:bold,outline:5);
    }
    void Cycle(int n){selected=(selected+n+decks.Count)%decks.Count;Sound("nextpage");Home();}
    void RoomOptions(){
        var pane=Dialog("好友对战",586,355);
        Btn("创建房间",72,106,442,72,()=>{CloseModal();Join(Op.Create);},true,25,pane,"plus");
        var id=Field("","六位房间码",72,218,244,62,6,pane);
        void Enter(){var room=id.Text.Trim();CloseModal();Join(Op.Join,room);}
        id.TextSubmitted+=_=>Enter();Btn("加入房间",330,215,184,68,Enter,false,22,pane,"log-in");id.GrabFocus();
    }
    void Settings(){
        var pane=Dialog("设置",640,328);
        Text("独立服",54,108,104,58,20,Dim,pane);
        var url=Field(endpoint,"ws://127.0.0.1:9071",164,108,414,58,180,pane);
        Tool(muted?"volume-x":"volume-2",muted?"开启音效":"静音",65,207,63,()=>{endpoint=url.Text.Trim();muted=!muted;Settings();},pane);
        bool full=DisplayServer.WindowGetMode()==DisplayServer.WindowMode.Fullscreen;
        Tool(full?"minimize":"maximize",full?"窗口模式":"全屏",144,207,63,()=>{endpoint=url.Text.Trim();DisplayServer.WindowSetMode(full?DisplayServer.WindowMode.Windowed:DisplayServer.WindowMode.Fullscreen);Settings();},pane);
        Btn("保存",329,205,248,71,()=>{endpoint=url.Text.Trim();CloseModal();},true,24,pane,"check");
    }
    void Waiting(){
        Screen("waiting");Text("房间码",400,214,800,66,43,Gold,face:titleFont,outline:6);
        Text(code,400,280,800,158,108,Ivory,face:digits,outline:11);
        note=Text("等待对手加入",400,443,800,55,24,Dim,face:bold,outline:4);
        Btn("复制房间码",537,556,255,73,()=>{DisplayServer.ClipboardSet(code);Notify("房间码已复制");},true,23,icon:"copy");
        Btn("离开房间",808,556,255,73,Back,false,23,icon:"arrow-left");
    }
}
