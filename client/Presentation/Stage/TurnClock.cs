using Ember.UI;
using Godot;
using View=Ember.Wire.View;

namespace Ember.Presentation;

internal sealed class TurnClock
{
    readonly Node3D body;
    readonly MeshInstance3D plunger,gear,needle,bolt;
    readonly ShaderMaterial key=Foundry.Alloy(),dial=Foundry.Alloy(),light=Foundry.Alloy();
    Tween? press,switchTurn;
    bool enabled,urgent,initialized,local;
    float glow;

    public TurnClock(Node world) {
        body=Foundry.Mount(world,"TurnEngine",Foundry.Alloy());
        body.Position=BattleStage3D.Feet(new(1468,398));
        MeshInstance3D Part(string name)=>body.FindChild(name,true,false) as MeshInstance3D
            ?? throw new InvalidDataException($"Turn mechanism missing {name}");
        plunger=Part("Plunger");plunger.MaterialOverride=key;
        gear=Part("Ratchet");needle=Part("Needle");
        Part("Dial").MaterialOverride=dial;
        bolt=Part("Catch");bolt.MaterialOverride=light;
        dial.SetShaderParameter("enamel",new Color("16323b"));
    }

    public void Sync(View v,bool snap) {
        bool ours=v.Actor==v.Side;
        enabled=v.Legal.Any(c=>c.Kind==Wire.Kind.End);
        bool done=enabled && v.Legal.Count==1;
        glow=done?.37f:enabled?.12f:0;
        key.SetShaderParameter("enamel",new Color(done?"227553":enabled?"bc4119":"29303b"));
        light.SetShaderParameter("enamel",done?UiSkin.Jade:enabled?UiSkin.Aqua:UiSkin.Brass);
        light.SetShaderParameter("hover",done?1f:0f);
        press?.Kill();press=null;
        key.SetShaderParameter("hover",glow);
        plunger.Position=new(0,0,enabled?0:-.075f);
        plunger.Rotation=Vector3.Zero;
        if(!snap && initialized && ours==local)return;
        local=ours;
        float angle=ours?0:Mathf.Pi*.5f,depth=ours?-.48f:-.31f;
        switchTurn?.Kill();switchTurn=null;
        if(snap || !initialized) {
            gear.Rotation=new(0,0,angle);bolt.Position=new(0,depth,0);
        } else {
            switchTurn=body.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
            switchTurn.TweenProperty(gear,"rotation:z",angle,.48);
            switchTurn.TweenProperty(bolt,"position:y",depth,.22);
        }
        initialized=true;
    }

    public void TimeLeft(double seconds) {
        if(!GodotObject.IsInstanceValid(needle))return;
        needle.Rotation=new(0,0,(float)(seconds%60)*Mathf.Tau/60);
        bool danger=seconds<=10;
        if(danger==urgent)return;
        urgent=danger;
        dial.SetShaderParameter("enamel",new Color(danger?"8b210f":"16323b"));
    }

    public void Bind(Button hit,Label label) {
        void Push(float depth,float tilt,float shine,float offset) {
            if(!enabled || !GodotObject.IsInstanceValid(plunger))return;
            press?.Kill();
            press=plunger.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
            press.TweenProperty(plunger,"position:z",depth,.085);
            press.TweenProperty(plunger,"position:y",-offset*.01f,.085);
            press.TweenProperty(plunger,"rotation:x",tilt,.085);
            press.TweenProperty(key,"shader_parameter/hover",shine,.085);
            press.TweenProperty(label,"position:y",offset,.085);
        }
        hit.MouseEntered+=()=>Push(.09f,-.06f,.68f,-1);
        hit.MouseExited+=()=>Push(0,0,glow,0);
        hit.ButtonDown+=()=>Push(-.092f,.065f,.08f,3);
        hit.ButtonUp+=()=>Push(0,0,glow,0);
    }

    public void Remove() {
        if(GodotObject.IsInstanceValid(body)){body.Hide();body.QueueFree();}
    }
}
