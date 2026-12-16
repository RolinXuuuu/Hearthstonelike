using Ember.Model;
using Ember.Presentation;
using Godot;
using static Ember.UI.UiSkin;
using V=Godot.Vector2;

namespace Ember.UI;

internal sealed partial class UiSkin
{
    public void BindInspection(Control item,Func<Card> resolve,Action? dismiss=null) {
        item.GuiInput+=e=>{
            if(e is not InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true} ||
               Selecting || ModalOpen || !item.IsVisibleInTree())return;
            item.AcceptEvent();dismiss?.Invoke();Examine(resolve());
        };
    }
    public void CloseInspection() {if(modal?.Name=="InspectionRoom")CloseModal();}
    public void Examine(Card card) {
        if(ModalOpen || Selecting || !Stage.IsVisibleInTree() || Catalogue.BuiltIn.Index.Find(card.Id)==null)return;
        HidePreview();
        modal=RectAt(0,0,1600,900,new Color("080911d8"));
        modal.Name="InspectionRoom";modal.ZIndex=65;modal.MouseFilter=Control.MouseFilterEnum.Stop;
        var viewer=Put(new Orrery(),0,0,1600,900,modal);
        viewer.Open(this,card);
        Sound("modalwindow_swoosh_enter",-16);
    }
    public Node3D TwoSided(Node3D holder,Card card) {
        var spindle=new Node3D{Name="Spindle"};holder.AddChild(spindle);
        var print=DisplayCard(spindle,card);print.Position=new(0,0,.052f);
        var reverse=MountCard(spindle,null,card.Faction,null);
        reverse.Rotation=new(0,Mathf.Pi,0);reverse.Position=new(0,0,-.052f);
        return spindle;
    }
    public static string CardRole(Card card)=>Role(card);
}

internal sealed partial class Orrery : Control
{
    UiSkin ui=null!;
    CardTrail trail=null!;
    Node3D desk=null!,platen=null!,spindle=null!,iris=null!,scaleRing=null!,bezel=null!;
    Control? captions;
    V? start;
    V startAngle,rotation,aim;
    float step,turn;
    int page;

    public void Open(UiSkin skin,Card card) {
        Name="Orrery";MouseFilter=MouseFilterEnum.Stop;PivotOffset=Size*.5f;
        ui=skin;trail=new(Catalogue.BuiltIn.Index,card);
        var view=new SubViewport{Name="OrreryView",Size=new(1920,1080),TransparentBg=true,OwnWorld3D=true,
            GuiDisableInput=true,Msaa3D=Viewport.Msaa.Msaa2X,RenderTargetUpdateMode=SubViewport.UpdateMode.WhenVisible};
        AddChild(view);
        view.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=9,Position=Vector3.Back*17,Current=true});
        Foundry.Light(view);
        desk=Foundry.Mount(view,"Orrery",Foundry.Alloy());
        Node3D Part(string name)=>(Node3D)desk.FindChild(name,true,false);
        iris=Part("Iris");scaleRing=Part("Register");bezel=Part("Aperture");
        ui.Put(new TextureRect{Texture=view.GetTexture(),ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            MouseFilter=MouseFilterEnum.Ignore},0,0,1600,900,this);
        var key=ui.Tool("x","关闭",1418,73,54,ui.CloseModal,this);key.Name="ClosePrint";
        void Bind(string part,string icon,string tip,int x,Action move) {
            var knob=Part(part);var surface=Foundry.Alloy();((MeshInstance3D)knob).MaterialOverride=surface;
            var hit=ui.Hit(x-34,764,68,68,()=>{move();ui.Sound("select",-17);},this);
            hit.Name=part;hit.TooltipText=tip;ui.Icon(icon,19,19,30,hit,Ivory);
            hit.MouseEntered+=()=>surface.SetShaderParameter("hover",.63f);
            hit.MouseExited+=()=>surface.SetShaderParameter("hover",0f);
            hit.ButtonDown+=()=>knob.Position=Vector3.Forward*.058f+new Vector3((x-800)*.01f,-3.48f,0);
            hit.ButtonUp+=()=>knob.Position=new((x-800)*.01f,-3.48f,0);
        }
        Bind("ReverseKey","layers","翻面",438,Flip);
        Bind("ResetKey","rotate-ccw","复位",514,()=>aim=V.Zero);
        var touch=ui.Hit(245,114,464,620,parent:this);touch.Name="RotatePrint";
        touch.MouseDefaultCursorShape=CursorShape.Drag;
        touch.GuiInput+=e=>{
            if(e is InputEventMouseButton{ButtonIndex:MouseButton.Left} press) {
                if(press.Pressed) {start=press.Position;startAngle=aim;}
                else if(start is {} at) {
                    start=null;
                    if(press.Position.DistanceTo(at)<5)Flip();
                }
            } else if(e is InputEventMouseMotion m && start is {} origin) {
                if((m.ButtonMask&MouseButtonMask.Left)==0){start=null;return;}
                var v=m.Position-origin;
                aim=new(Math.Clamp(startAngle.X-v.Y*.004f,-.7f,.7f),startAngle.Y+v.X*.009f);
            }
        };
        ShowPrint();
        CreateTween().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out)
            .TweenProperty(this,"scale",V.One,.23).From(V.One*.91f);
    }
    void Flip() {
        aim=new(0,Mathf.Round(aim.Y/Mathf.Pi)*Mathf.Pi+Mathf.Pi);
        ui.Sound("nextpage",-17);
    }
    public override void _Input(InputEvent input) {
        if(!IsVisibleInTree() || !ui.ModalOpen)return;
        if(input is InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true}) {
            GetViewport().SetInputAsHandled();
            if(trail.Back())ShowPrint();else ui.CloseModal();
        }
    }
    public override void _Process(double delta) {
        float dt=(float)delta;
        turn=Mathf.Lerp(turn,step,1-Mathf.Exp(-6*dt));
        rotation=rotation.Lerp(aim,1-Mathf.Exp(-(start==null?12:22)*dt));
        spindle.Rotation=new(rotation.X,rotation.Y,0);
        // Move the axle toward the camera as either edge turns into the bed.
        spindle.Position=new(-3.23f,.28f,.86f+2.73f*Math.Abs(Mathf.Sin(rotation.X))+2.02f*Math.Abs(Mathf.Sin(rotation.Y)));
        scaleRing.Rotation=new(0,0,-turn-.18f*rotation.Y);
        bezel.Rotation=new(0,0,.54f*turn+.32f*rotation.Y);
        iris.Rotation=new(0,0,.33f*turn-.6f*rotation.X);
    }
    void ShowPrint() {
        start=null;rotation=new(.14f,-.73f);aim=V.Zero;step+=Mathf.Tau/7;page=0;
        if(IsInstanceValid(platen)){platen.Hide();platen.QueueFree();}
        platen=new Node3D{Name=$"Plate{trail.Current.Id}"};desk.AddChild(platen);
        spindle=ui.TwoSided(platen,trail.Current);spindle.Scale=Vector3.One*1.64f;
        _Process(0);
        Engrave();
    }

    static string Provenance(Card card) => card.Pack switch {
        "core"=>"核心", "legacy"=>"怀旧", _ when card.Id==9008=>"后手水晶",
        _ when card.Kind=="power"=>"职业技能", _=>"衍生牌"
    };
    static string Relation(string kind)=>kind switch {
        "source"=>"来源", "enemy"=>"对手召唤", "legacy"=>"附加亡语", "transform"=>"变形",
        "equip"=>"装备", "gain"=>"获得", _=>"召唤"
    };
    static string Details(Card card) {
        string type=CardRole(card);
        var tags=new List<string>{Provenance(card),type};
        if(card.Rarity!="")tags.Add(card.Rarity switch {
            "LEGENDARY"=>"传说", "EPIC"=>"史诗", "RARE"=>"稀有", "COMMON"=>"普通", _=>"基础"
        });
        if(CardFilters.School(card.School) is {} school)tags.Add(school);
        tags.AddRange(card.Races.Select(CardFilters.Race));
        return string.Join("   ·   ",tags);
    }
    static string ClassLine(Card card) {
        var tags=(card.ClassIds.Length==0?new[]{card.Faction}:card.ClassIds).Select(f=>Factions[f]).ToList();
        string[] runeNames=["鲜血","冰霜","邪恶"];
        for(int i=0;i<card.Runes.Length;i++)if(card.Runes[i]>0)tags.Add($"{runeNames[i]} × {card.Runes[i]}");
        if(card.Limit>0)tags.Add(card.Implemented?$"套牌上限 {card.Limit}":"仅构筑");
        return string.Join("   ·   ",tags);
    }
    static string Changes(Card card,Card? printed) {
        if(printed==null)return "";
        var changes=new List<string>();
        void Compare(string tag,int then,int now) {if(then!=now)changes.Add($"{tag} {then} → {now}");}
        Compare("费用",printed.Cost,card.Cost);
        if(card.Kind is "unit" or "weapon")Compare("攻击",printed.Attack,card.Attack);
        if(card.Kind is "unit" or "weapon" or "location")Compare(card.Kind=="unit"?"生命":"耐久",printed.Health,card.Health);
        return string.Join("     ",changes);
    }
    void Engrave() {
        if(IsInstanceValid(captions)){captions!.Hide();captions.QueueFree();}
        captions=ui.Group(0,0,1600,900,this);
        if(platen.GetNodeOrNull<Node3D>("Proofs") is {} old){old.Hide();platen.RemoveChild(old);old.QueueFree();}
        var proofs=new Node3D{Name="Proofs"};platen.AddChild(proofs);
        var card=trail.Current;
        Label Line(string text,int y,int w,int h,int size,Color hue,string name,Font? font=null) {
            font??=ui.bold;
            while(size>13 && font.GetStringSize(text,fontSize:size).X>w-4)size--;
            var line=ui.Text(text,1180-w*.5f,y,w,h,size,hue,captions,face:font,outline:2);
            line.Name=name;return line;
        }
        if(trail.CanReturn) {
            var prev=ui.Tool("arrow-left","返回上张",125,75,58,()=>{if(trail.Back())ShowPrint();},captions);
            prev.Name="ParentPrint";
        }
        Line(card.Name,130,410,54,33,Ivory,"PrintName");
        Line(Details(card),200,465,41,21,Gold,"PrintMetadata");
        Line(ClassLine(card),410,471,42,20,Aqua,"PrintClass");
        var changes=Changes(card,trail.Original);
        int height=changes==""?125:92;
        string text=card.Text.Length>0?card.Text:CardRole(card);
        int size=26;
        while(size>15 && ui.bold.GetMultilineStringSize(text,HorizontalAlignment.Center,455,size,-1,
            TextServer.LineBreakFlag.Mandatory|TextServer.LineBreakFlag.GraphemeBound).Y>height-5)size--;
        var rule=ui.Text(text,949,267,462,height,size,Ivory,captions,face:ui.bold,outline:2);
        rule.Name="PrintRules";rule.AutowrapMode=TextServer.AutowrapMode.Arbitrary;rule.AddThemeConstantOverride("line_spacing",0);
        if(changes!="")Line(changes,363,470,33,19,Jade,"PrintChanges");
        if(!string.IsNullOrWhiteSpace(card.Artist))Line(card.Artist,799,494,39,18,Dim,"Artist",ui.digits);
        var links=trail.Links.ToArray();
        if(links.Length==0) {
            Line("卡牌原画",495,396,44,24,Gold,"RailTitle",ui.titleFont);
            if(ui.Illustrations.Get(card.Id) is {} art) {
                float w=200f*art.GetWidth()/art.GetHeight();
                ui.Plate(1180-w/2,564,w,200,Ink,captions,15,4,false,Brass,$"Art/{card.Id}");
                foreach(var s in new[]{-1,1}) {
                    float x=1180+s*(w*.25f+127);
                    ui.Icon(s<0?"sparkles":"layers",x-15,621,30,captions,Gold);
                    ui.Text(s<0?Provenance(card):CardRole(card),x-51,665,102,34,19,Dim,captions,face:ui.bold);
                }
            } else Line("缺少原画",640,330,50,23,Dim,"MissingArt");
            return;
        }
        const int slots=4;
        int pages=(links.Length+slots-1)/slots;
        Line(pages==1?"关联卡牌":$"关联卡牌    {page+1} / {pages}",495,365,44,24,Gold,"RailTitle",ui.titleFont);
        if(pages>1)foreach(int dir in new[]{-1,1}) {
            var turnKey=ui.Tool(dir<0?"chevron-left":"chevron-right",dir<0?"上一页":"下一页",1158+dir*181,492,44,
                ()=>{page+=dir;Engrave();},captions);
            Disable(turnKey,page+dir<0 || page+dir>=pages);
        }
        var visible=links.Skip(page*slots).Take(slots).ToArray();
        for(int i=0;i<visible.Length;i++) {
            var link=visible[i];var other=Catalogue.BuiltIn.Index.Find(link.Card)!;
            float x=1180+(i-(visible.Length-1)*.5f)*(visible.Length==4?121:146);
            var slot=new Node3D{Name=$"Proof{other.Id}",Position=new((x-800)*.01f,-1.93f,.1f)};
            proofs.AddChild(slot);
            var print=ui.DisplayCard(slot,other);float scale=visible.Length==4?.46f:.504f;
            print.Scale=Vector3.One*scale;
            ui.Text(Relation(link.Kind),x-57,555,114,36,18,link.Kind=="source"?Aqua:Gold,captions,face:ui.bold,outline:2);
            var button=ui.Hit(x-58,587,116,178,()=>{if(trail.Follow(other.Id)){ui.Sound("nextpage",-15);ShowPrint();}},captions);
            button.Name=$"Follow{other.Id}";button.TooltipText=other.Name;
            Tween? lift=null;
            void Move(bool up) {
                if(!IsInstanceValid(slot) || !slot.IsVisibleInTree())return;
                lift?.Kill();lift=slot.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                lift.TweenProperty(slot,"position:z",up?.66f:.1f,.15);
                lift.TweenProperty(slot,"rotation:y",up?-.22f:0f,.15);
                lift.TweenProperty(slot,"scale",Vector3.One*(up?1.11f:1f),.15);
            }
            button.MouseEntered+=()=>Move(true);button.MouseExited+=()=>Move(false);
        }
    }
}
