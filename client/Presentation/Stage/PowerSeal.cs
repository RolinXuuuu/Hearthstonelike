using Ember.UI;
using Godot;

namespace Ember.Presentation;

internal sealed class PowerSeal
{
    readonly Node3D socket,pivot,ring;
    readonly ShaderMaterial enamel=Foundry.Alloy(),housing=Foundry.Alloy();
    Tween? flip,press;
    bool used,ready;
    public int Faction {get;}

    public PowerSeal(Node world,int faction,bool ours) {
        Faction=faction;
        socket=Foundry.Mount(world,"PowerSocket",housing);
        socket.Name=ours?"LocalPower":"RivalPower";
        socket.Position=BattleStage3D.Feet(new Vector2(964,BattleStage3D.Leader(ours).Y));
        socket.RotationDegrees=new(-6,4,0);
        ring=Part("Escapement");
        var back=Part("Interlock");
        pivot=new Node3D{Name="Hinge"};socket.AddChild(pivot);
        back.Reparent(pivot,false);
        enamel.SetShaderParameter("enamel",UiSkin.Ink.Lerp(UiSkin.Accent(faction),.51f));
        Foundry.Mount(pivot,$"Seal{faction}",enamel);
    }
    Node3D Part(string name)=>socket.FindChild(name,true,false) as Node3D
        ?? throw new InvalidDataException($"Missing power socket component: {name}");

    public void Sync(bool spent,bool available,bool snap) {
        press?.Kill();press=null;ready=available;
        socket.Position=new(socket.Position.X,socket.Position.Y,.43f);
        enamel.SetShaderParameter("hover",available?.32f:0f);
        housing.SetShaderParameter("ink",spent?.55f:0f);
        if(!snap && spent==used)return;
        used=spent;
        flip?.Kill();flip=null;
        float angle=spent?Mathf.Pi:0;
        if(snap) {
            pivot.Rotation=new(0,angle,0);ring.Rotation=new(0,0,-angle*.25f);
            pivot.Position=Vector3.Zero;return;
        }
        flip=socket.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.InOut);
        flip.TweenProperty(pivot,"rotation:y",angle,.38);
        flip.TweenProperty(ring,"rotation:z",-angle*.25f,.43);
        flip.TweenProperty(pivot,"position:z",.42f,.16).SetEase(Tween.EaseType.Out);
        flip.TweenProperty(pivot,"position:z",0f,.20).SetDelay(.18);
    }
    public void Bind(Button hit) {
        void Touch(float depth,float light) {
            if(!ready || used || !GodotObject.IsInstanceValid(socket))return;
            press?.Kill();press=socket.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
            press.TweenProperty(socket,"position:z",depth,.09);
            press.TweenProperty(enamel,"shader_parameter/hover",light,.1);
        }
        hit.MouseEntered+=()=>Touch(.56f,.87f);
        hit.MouseExited+=()=>Touch(.43f,.32f);
        hit.ButtonDown+=()=>Touch(.30f,1.15f);
        hit.ButtonUp+=()=>Touch(.43f,.32f);
    }
    public void Remove() {
        if(GodotObject.IsInstanceValid(socket)){socket.Hide();socket.QueueFree();}
    }
}
