using Godot;
using V=Godot.Vector2;

namespace Ember.Presentation;

// One reusable projection between the board surface and the pieces. Both the sweep and the
// contact sparks use the attack clock, including when queued actions accelerate playback.
internal sealed class StrikeWake
{
    readonly ShaderMaterial surface=new(){Shader=GD.Load<Shader>("res://Presentation/Shaders/strike.gdshader")};
    readonly QuadMesh strip=new();
    MeshInstance3D? emitter;
    double time,duration;
    public void Start(SubViewport world,V from,V to,int card,double seconds,double elapsed=0) {
        var axis=new V(to.X-from.X,from.Y-to.Y);
        var span=axis.Length()*.01f;
        if(span<1.1f)return;
        if(!GodotObject.IsInstanceValid(emitter) || emitter!.GetParent()!=world) {
            emitter=new MeshInstance3D{Name="StrikeWake",Mesh=strip,MaterialOverride=surface,
                CastShadow=GeometryInstance3D.ShadowCastingSetting.Off};
            world.AddChild(emitter);
        }
        var (color,arms,width)=card switch {
            1000648=>("ff8b33",2,.96f),1069668=>("95cfff",3,.74f),
            1000090=>("7ceaff",4,1.08f),1069542=>("5fffc4",1,1.04f),
            9201=>("fff0a3",2,.73f),9202=>("beff4e",1,.72f),9239=>("ff5925",3,1.16f),9240=>("ffc658",2,.56f),
            9003=>("ff8d39",3,.79f),9004=>("ffd68d",1,1.09f),9005=>("52ffcf",2,.86f),9006=>("ab8eff",4,.77f),
            _=>("ffcb67",2,.83f)
        };
        strip.Size=new(span+2.65f,3.82f);
        emitter!.Position=BattleStage3D.Feet((from+to)*.5f)+Vector3.Forward*.11f;
        emitter.Rotation=new(0,0,axis.Angle());
        surface.SetShaderParameter("extent",strip.Size);
        surface.SetShaderParameter("span",span);
        surface.SetShaderParameter("tint",new Color(color));
        surface.SetShaderParameter("arms",(float)arms);
        surface.SetShaderParameter("width",width);
        time=0;duration=seconds;emitter.Show();Advance(elapsed);
    }
    public void Advance(double dt) {
        if(duration<=0)return;
        time+=dt;
        if(time>=duration){Clear();return;}
        surface.SetShaderParameter("phase",(float)(time/duration));
    }
    public void Clear() {
        duration=0;
        if(GodotObject.IsInstanceValid(emitter))emitter!.Hide();
    }
}
