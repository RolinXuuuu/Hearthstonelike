using static Ember.Presentation.Palette;
using Ember.Model;
using Ember.Presentation;
using Godot;
using V=Godot.Vector2;

namespace Ember.UI;

internal sealed class MechanicalDesk
{
    const float Tilt=.215f;
    readonly UiCanvas ui;
    readonly CardRenderer prints;
    readonly CardInspector inspector;
    readonly Node3D machine,console,ratchet,gauge;
    readonly SubViewport view;
    readonly Dictionary<string,MeshInstance3D> parts;
    readonly List<(Node3D leaf,Button hit)> leaves=[];
    Node3D? piece;
    Tween? turn;
    float rotation;

    public MechanicalDesk(UiCanvas skin,CardRenderer prints,CardInspector inspector) {
        ui=skin;this.prints=prints;this.inspector=inspector;
        view=new SubViewport{Name="ConsoleView",OwnWorld3D=true,
            RenderTargetUpdateMode=SubViewport.UpdateMode.WhenVisible,GuiDisableInput=true};
        ui.Table.Attach(view,true);
        ui.Stage.AddChild(view);
        view.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=9,
            Position=new(0,0,19),Near=.1f,Far=30,Current=true});
        Foundry.Light(view);
        machine=new Node3D{Rotation=new(-Tilt,0,0)};view.AddChild(machine);
        console=Foundry.Mount(machine,"Console", Foundry.Alloy(true));
        parts=console.FindChildren("*","MeshInstance3D",true,false).Cast<MeshInstance3D>()
            .ToDictionary(n=>n.Name.ToString());
        ratchet=parts["Ratchet"];gauge=parts["Gauge"];
        parts["Inscription"].CastShadow=GeometryInstance3D.ShadowCastingSetting.Off;
        foreach(var (name,gear) in parts.Where(p=>p.Key.StartsWith("Wheel",StringComparison.Ordinal))) {
            float spin=name[5]=='L'?Mathf.Tau:-Mathf.Tau;
            gear.CreateTween().SetLoops().TweenProperty(gear,"rotation:z",spin,95).From(0f);
        }
        ui.Put(new TextureRect{Texture=view.GetTexture(),ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            MouseFilter=Control.MouseFilterEnum.Ignore},0,0,1600,900);
        machine.CreateTween().TweenProperty(machine,"rotation:x",-Tilt,.48).From(-.30f)
            .SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
    }

    static Vector3 Point(float x,float y,float depth)=>new((x-800)*.01f,
        ((450-y)*.01f-depth*Mathf.Sin(Tilt))/Mathf.Cos(Tilt),depth);

    public Button Key(string id,float x,float y,float width,float height,Action action,
                      string text="",string? icon=null,int font=20,string tip="") {
        var cap=parts[id];var basePos=cap.Position;
        var finish=Foundry.Alloy();cap.MaterialOverride=finish;
        var b=ui.Hit(x-width/2,y-height/2,width,height,()=>{ui.Sound("select");action();});
        b.Name=id;b.TooltipText=tip;
        var enamel=ui.Group(0,0,width,height,b);
        float symbol=font*1.15f,space=icon!=null && text!=""?symbol+6:0;
        if(text!="")ui.Text(text,space,0,width-space,height,font,Ivory,enamel,face:ui.Fonts.Bold,outline:3);
        if(icon!=null)ui.Icon(icon,(width-space-font*text.Length-(space==0?symbol:0))*.5f,
            (height-symbol)*.5f,symbol,enamel,id=="Practice"?Ivory:Gold);
        Tween? motion=null;
        void Move(float amount,float glow) {
            motion?.Kill();motion=b.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
            motion.TweenProperty(cap,"position",basePos+new Vector3(0,.016f,.112f)*amount,.095);
            motion.TweenProperty(enamel,"position:y",-4f*amount,.095);
            motion.TweenProperty(finish,"shader_parameter/hover",glow,.11);
        }
        b.MouseEntered+=()=>{Move(.54f,.63f);ui.Sound("menu_hover",-21);};
        b.MouseExited+=()=>Move(0,0);
        b.ButtonDown+=()=>Move(-1,.95f);
        b.ButtonUp+=()=>{if(b.IsHovered())Move(.54f,.63f);else Move(0,0);};
        return b;
    }

    public void SetDeck(DeckBook book,int direction,Action edit) {
        var deck=book.Current;
        turn?.Kill();rotation+=direction*Mathf.Tau/12;
        turn=machine.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quart).SetEase(Tween.EaseType.Out);
        turn.TweenProperty(ratchet,"rotation:z",rotation,.55);
        turn.TweenProperty(gauge,"rotation:z",-rotation*2,.68);
        piece?.Hide();piece?.QueueFree();
        piece=Foundry.Mount(machine,$"Warden{deck.Faction}",Foundry.Alloy());
        piece.Position=Point(449,423,1.24f);
        piece.Scale=Vector3.One*1.07f;
        piece.Rotation=new(Tilt-.052f,.13f,0);
        turn.TweenProperty(piece,"rotation:y",.13f,.52).From((direction==0?1:direction)*1.6f);
        turn.TweenProperty(piece,"position:z",1.24f,.46).From(.26f);
        WardenMotion.Attach(piece,deck.Faction,true);
        foreach(var (leaf,hit) in leaves) {
            hit.Hide();hit.QueueFree();leaf.Hide();leaf.QueueFree();
        }
        leaves.Clear();
        var choices=deck.Cards.Distinct().Select(id=>book.Cards[id]).OrderByDescending(c=>c.Faction!=0)
            .ThenByDescending(c=>c.Kind=="unit").ThenByDescending(c=>c.Cost).Take(3).ToArray();
        for(int i=choices.Length-1;i>=0;i--) {
            float offset=choices.Length==2?i-.5f:i==0?0:i==1?-1:1;
            PlaceCard(choices[i],offset,edit);
        }
    }

    // Depth separates the metal frames even along the overlapping edge of the fan.
    void PlaceCard(Card card,float offset,Action edit) {
        float x=1148+offset*139,y=281+Math.Abs(offset)*37,z=.48f-Math.Abs(offset)*.51f;
        var home=Point(x,y,z);var pose=new Vector3(.135f,-offset*.073f,-offset*.245f);
        var leaf=new DisplayLeaf{Name=$"Leaf{card.Id}",Position=home,Rotation=pose};machine.AddChild(leaf);
        var print=prints.DisplayCard(leaf,card);
        leaf.Print=print;
        print.Scale=new(.86f,.86f,.73f);
        var hit=ui.Hit(x-99,y-135,198,270,edit);hit.Name=$"Inspect{card.Id}";
        inspector.BindInspection(hit,()=>card);
        hit.Rotation=-pose.Z;
        Tween? motion=null;
        void Lift(bool raised) {
            motion?.Kill();motion=leaf.CreateTween().SetParallel().SetEase(Tween.EaseType.Out).SetTrans(Tween.TransitionType.Cubic);
            motion.TweenProperty(leaf,"position",raised?Point(x,267,1.56f):home,.21);
            motion.TweenProperty(leaf,"rotation",raised?new Vector3(Tilt,0,0):pose,.21);
            motion.TweenProperty(leaf,"scale",Vector3.One*(raised?1.16f:1),.21);
            if(!raised)leaf.TiltTo(Vector3.Zero);
        }
        hit.MouseEntered+=()=>{Lift(true);ui.Sound("in_game_hover",-18);};
        hit.GuiInput+=e=>{
            if(e is not InputEventMouseMotion m || !hit.IsHovered())return;
            var p=(m.Position/hit.Size-V.One*.5f)*2;
            leaf.TiltTo(new(-p.Y*.16f,-p.X*.26f,-p.X*.04f));
        };
        hit.MouseExited+=()=>Lift(false);
        leaf.Position=home+new Vector3(-offset*1.29f,-.61f,0);leaf.Rotation=new(.22f,-.67f,0);
        Lift(false);
        leaves.Add((leaf,hit));
    }
}

internal sealed partial class DisplayLeaf : Node3D
{
    public Node3D Print=null!;
    Vector3 target;
    public void TiltTo(Vector3 aim) {target=aim;SetProcess(true);}
    public override void _Process(double delta) {
        var next=Print.Rotation.Lerp(target,1-Mathf.Exp(-23*(float)delta));
        if(next.DistanceSquaredTo(target)<.000001f){next=target;SetProcess(false);}
        Print.Rotation=next;
    }
}
