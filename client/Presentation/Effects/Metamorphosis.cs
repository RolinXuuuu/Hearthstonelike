using Godot;

namespace Ember.Presentation;

// Only the incoming actor belongs to the stage. The outgoing print cannot be targeted.
internal sealed class Metamorphosis
{
    const double Span=.48;
    sealed record Sweep(BattlePiece Outgoing,BattlePiece Incoming,MeshInstance3D Light,ShaderMaterial Beam,float Center) {
        public double Time;
    }
    readonly Dictionary<int,Sweep> live=[];
    readonly Shader beam=GD.Load<Shader>("res://Presentation/Shaders/metamorphosis.gdshader");

    public void Start(SubViewport world,int id,int from,int flags,BattlePiece into,double elapsed=0,bool simple=false) {
        Finish(id);
        if(simple || from<=0 || from==into.Card || elapsed>=Span)return;
        var old=into.Recreate(world,from,flags);
        old.Root.Name=$"Former{id}";
        old.Root.Transform=into.Root.Transform;
        var hue=new Color(into.Card switch {9201=>"ac87ff",9202=>"53ffbb",9239=>"ff9958",_=>"73ecff"});
        var effect=new ShaderMaterial{Shader=beam};effect.SetShaderParameter("tint",hue);
        var light=new MeshInstance3D{Name=$"Transmute{id}",Mesh=new QuadMesh{Size=Vector2.One*3.05f},
            Position=into.Root.Position+Vector3.Back*1.18f,MaterialOverride=effect,
            CastShadow=GeometryInstance3D.ShadowCastingSetting.Off};
        world.AddChild(light);
        old.Surface.SetShaderParameter("prism_color",hue);
        into.Surface.SetShaderParameter("prism_color",hue);
        old.Surface.SetShaderParameter("transmute",1f);
        into.Surface.SetShaderParameter("transmute",-1f);
        live[id]=new(old,into,light,effect,into.Root.Position.Y);
        Advance(id,live[id],elapsed);
    }
    public void Tick(double delta) {
        if(live.Count==0)return;
        foreach(var (id,sweep) in live.ToArray())Advance(id,sweep,delta);
    }
    void Advance(int id,Sweep sweep,double delta) {
        sweep.Time+=delta;
        if(sweep.Time>=Span || !GodotObject.IsInstanceValid(sweep.Incoming.Root) ||
            !GodotObject.IsInstanceValid(sweep.Outgoing.Root) || sweep.Incoming.Root.IsQueuedForDeletion() ||
            sweep.Incoming.Root.Position.DistanceSquaredTo(sweep.Outgoing.Root.Position)>.001f) {
            Finish(id);return;
        }
        float phase=(float)(sweep.Time/Span);
        float y=(Mathf.SmoothStep(.035f,.91f,phase)-.5f)*1.99f;
        sweep.Outgoing.Surface.SetShaderParameter("horizon",sweep.Center+y);
        sweep.Incoming.Surface.SetShaderParameter("horizon",sweep.Center+y);
        sweep.Beam.SetShaderParameter("phase",phase);sweep.Beam.SetShaderParameter("horizon",y);
    }
    void Finish(int id) {
        if(!live.Remove(id,out var sweep))return;
        if(GodotObject.IsInstanceValid(sweep.Incoming.Root))sweep.Incoming.Surface.SetShaderParameter("transmute",0f);
        foreach(var part in new Node3D[]{sweep.Outgoing.Root,sweep.Light})
            if(GodotObject.IsInstanceValid(part)){part.Hide();part.QueueFree();}
    }
    public void Clear() {
        foreach(int id in live.Keys.ToArray())Finish(id);
    }
}
