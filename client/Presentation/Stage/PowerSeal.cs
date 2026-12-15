using Ember.UI;
using Godot;

namespace Ember.Presentation;

internal sealed class PowerSeal
{
    readonly Node3D socket,pivot,ring;
    readonly MeshInstance3D insignia;
    Node3D? projection;
    Button? hotspot;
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
        insignia=(MeshInstance3D)Part("Insignia");
    }
    public void ClearCast() {
        if(GodotObject.IsInstanceValid(projection)){projection!.Hide();projection.QueueFree();}
        projection=null;
    }
    public void Ignite(UiSkin ui,bool simple) {
        ClearCast();
        if(GodotObject.IsInstanceValid(hotspot))hotspot!.Hide();
        ui.Sound($"f1_power_{Faction}",-10);
        if(simple)return;
        // Reuse only the raised inlay of the seal, leaving the hinge free to flip underneath.
        var cue=new Node3D{Name=$"Invocation{Faction}",Position=Vector3.Back*.72f};
        socket.AddChild(cue);projection=cue;
        var paint=new Color(Faction switch {1=>"ffa549",2=>"ff6630",3=>"bcf679",4=>"ffd654",5=>"7fffd1",
            6=>"ff647a",7=>"4ebdff",8=>"e562ff",9=>"acff4d",10=>"47ff90",11=>"67e7ff",_=>"ffe0a6"});
        var light=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/invocation.gdshader")};
        light.SetShaderParameter("tint",paint);
        light.SetShaderParameter("school",Faction);
        var gold=Foundry.Alloy();
        var mark=new MeshInstance3D{Name="RaisedInlay",Mesh=insignia.Mesh,MaterialOverride=gold,
            CastShadow=GeometryInstance3D.ShadowCastingSetting.Off};
        cue.AddChild(mark);
        cue.AddChild(new MeshInstance3D{Name="Corona",Mesh=new QuadMesh{Size=Vector2.One*2.55f},MaterialOverride=light,
            CastShadow=GeometryInstance3D.ShadowCastingSetting.Off});
        void Sample(float t) {
            float release=Mathf.SmoothStep(0,.36f,t),settle=Mathf.SmoothStep(.49f,.88f,t);
            float beat=Mathf.Exp(-Mathf.Abs(t-.36f)*15),pulse=release-settle;
            mark.Scale=Vector3.One*Mathf.Max(.001f,1+1.02f*release+.28f*beat-2.02f*settle);
            mark.Position=new(0,.21f*pulse,.21f+.36f*pulse);
            mark.RotationDegrees=new(20*pulse,46*(release-1)-58*settle,(Faction%2==0?1:-1)*11*beat);
            mark.Visible=t<.88f;
            gold.SetShaderParameter("flash",.17f*beat);
            light.SetShaderParameter("phase",t);
        }
        Sample(0);
        var lift=cue.CreateTween();
        lift.TweenMethod(Callable.From<float>(Sample),0f,1f,.73);
        lift.TweenCallback(Callable.From(()=>{if(projection==cue)ClearCast();}));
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
            ClearCast();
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
        hotspot=hit;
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
        ClearCast();
        if(GodotObject.IsInstanceValid(socket)) {
            socket.Hide();socket.Name=$"Spent{socket.GetInstanceId()}";socket.QueueFree();
        }
    }
}
