using static Ember.Presentation.Palette;
using Ember.Model;
using Ember.Presentation;
using Godot;

namespace Ember.UI;

internal sealed class BinderyScene
{
    const float Tilt=.145f;
    readonly UiCanvas ui;
    readonly CardRenderer renderer;
    readonly Func<bool> canHover;
    readonly Node3D table;
    readonly Dictionary<string,MeshInstance3D> parts;
    readonly Dictionary<int,(Node3D slot,Vector3 home)> prints=[];
    readonly Dictionary<int,Tween> motion=[];
    readonly Tween?[] fills=new Tween?[8];
    readonly Tween?[] wheels=new Tween?[2];
    readonly ShaderMaterial[] glass=new ShaderMaterial[8];
    int[] ids=[];
    int direction;
    public BinderyScene(UiCanvas skin,CardRenderer renderer,Func<bool> canHover,int faction,Action change) {
        ui=skin;this.renderer=renderer;this.canHover=canHover;
        var world=new SubViewport{Name="BinderyView",OwnWorld3D=true,
            GuiDisableInput=true,RenderTargetUpdateMode=SubViewport.UpdateMode.WhenVisible};
        ui.Table.Attach(world,true);
        ui.Stage.AddChild(world);
        world.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=9,Position=Vector3.Back*18,Current=true});
        Foundry.Light(world);
        table=new Node3D{Name="Press",Rotation=new(-Tilt,0,0)};world.AddChild(table);
        var bench=Foundry.Mount(table,"Bindery",Foundry.Alloy(true));
        parts=bench.FindChildren("*","MeshInstance3D",true,false).Cast<MeshInstance3D>().ToDictionary(p=>p.Name.ToString());
        for(int i=0;i<8;i++) {
            var tube=parts[$"Vial{i}"];
            tube.MaterialOverride=glass[i]=Foundry.Alloy();tube.Scale=new(1,.01f,1);
        }
        ui.Put(new TextureRect{Texture=world.GetTexture(),ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            MouseFilter=Control.MouseFilterEnum.Ignore},0,0,1600,900);
        var enamel=Foundry.Alloy();enamel.SetShaderParameter("enamel",Suit(faction));
        var seal=Foundry.Mount(table,$"Seal{faction}",enamel);
        seal.Name=$"ClassSeal{faction}";seal.Position=At(332,52,.14f);seal.Scale=Vector3.One*.76f;
        seal.CreateTween().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out)
            .TweenProperty(seal,"rotation:x",Tilt,.42).From(-1.4f);
        var swap=ui.Hit(292,12,80,80,change);swap.TooltipText="切换职业";
        swap.MouseEntered+=()=>enamel.SetShaderParameter("hover",.8f);
        swap.MouseExited+=()=>enamel.SetShaderParameter("hover",0f);
    }
    static Vector3 At(float x,float y,float z)=>new((x-800)*.01f,((450-y)*.01f-z*Mathf.Sin(Tilt))/Mathf.Cos(Tilt),z);
    public Button Wheel(Control owner,int step,Action turn) {
        int index=step<0?0:1;
        var part=parts[step<0?"Rewind":"Advance"];
        var hit=ui.Hit(index==0?405:644,793,73,73,()=>{
            direction=step;ui.Sound("nextpage");
            for(int i=0;i<2;i++) {
                var wheel=parts[i==0?"Rewind":"Advance"];
                wheels[i]?.Kill();
                wheels[i]=wheel.CreateTween().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
                wheels[i]!.TweenProperty(wheel,"rotation:z",wheel.Rotation.Z-step*Mathf.Pi*.6f,.38);
            }
            turn();
        },owner);
        hit.Name=index==0?"PrevPage":"NextPage";
        hit.TooltipText=index==0?"上一页":"下一页";
        ui.Icon(index==0?"chevron-left":"chevron-right",18,18,37,hit,Ivory);
        var alloy=Foundry.Alloy();part.MaterialOverride=alloy;
        hit.MouseEntered+=()=>{if(!hit.Disabled)alloy.SetShaderParameter("hover",.84f);};
        hit.MouseExited+=()=>alloy.SetShaderParameter("hover",0f);
        return hit;
    }
    public void Fill(int i,float fraction,bool selected) {
        var vial=parts[$"Vial{i}"];
        glass[i].SetShaderParameter("enamel",selected?Gold:new Color("2cccca"));
        fills[i]?.Kill();
        vial.Visible=fraction>0;
        if(!vial.Visible){vial.Scale=new(1,.01f,1);fills[i]=null;return;}
        fills[i]=vial.CreateTween().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
        fills[i]!.TweenProperty(vial,"scale:y",Math.Max(.01f,fraction),.25);
    }
    public void Page(Card[] cards) {
        int[] next=cards.Select(c=>c.Id).ToArray();
        if(ids.SequenceEqual(next)) {
            foreach(var (id,part) in prints) {
                if(motion.Remove(id,out var tween))tween.Kill();
                part.slot.Position=part.home;part.slot.Rotation=new(.068f,0,0);
            }
            return;
        }
        ids=next;
        foreach(var old in prints.Values){old.slot.Hide();old.slot.QueueFree();}
        prints.Clear();motion.Clear();
        for(int i=0;i<cards.Length;i++) {
            var entry=new Node3D{Name=$"Clamp{i}"};table.AddChild(entry);
            var pose=new Vector3(.068f,0,0);
            var target=At(143.5f+i%5*211,317.5f+i/5*292,.24f);
            var print=renderer.DisplayCard(entry,cards[i]);print.Scale=Vector3.One*.755f;
            var move=entry.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
            entry.Position=target+new Vector3(direction*.32f,-.1f,.63f);
            entry.Rotation=pose+new Vector3(-.28f,direction*.94f,.019f);
            double delay=(direction<0?4-i%5:i%5)*.024+i/5*.027;
            move.TweenProperty(entry,"position",target,.27).SetDelay(delay);
            move.TweenProperty(entry,"rotation",pose,.31).SetDelay(delay);
            prints[cards[i].Id]=(entry,target);motion[cards[i].Id]=move;
        }
        direction=0;
    }
    public void Bind(Button button,int id) {
        var (slot,basePose)=prints[id];
        void Hover(bool up) {
            if(!GodotObject.IsInstanceValid(slot) || slot.IsQueuedForDeletion() || !button.IsVisibleInTree())return;
            if(motion.Remove(id,out var last))last.Kill();
            var lift=slot.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
            motion[id]=lift;
            lift.TweenProperty(slot,"position",basePose+(up?new Vector3(0,.016f,.31f):Vector3.Zero),.17);
            lift.TweenProperty(slot,"rotation",new Vector3(up?Tilt:.068f,up?.07f:0,0),.16);
        }
        button.MouseEntered+=()=>{if(canHover())Hover(true);};
        button.MouseExited+=()=>Hover(false);
    }
}
