using Ember.UI;
using Godot;
using V=Godot.Vector2;

namespace Ember.Presentation;

// The same clock advances the missile, the hit and the public battle events.
internal sealed class SpellArc(UiSkin ui)
{
    readonly Shader flight=GD.Load<Shader>("res://Presentation/Shaders/comet.gdshader");
    readonly Shader contact=GD.Load<Shader>("res://Presentation/Shaders/detonate.gdshader");
    readonly List<Shot> active=[];
    sealed class Shot(Control node,ShaderMaterial surface,Preset fx,V end) {
        public readonly Control Node=node;
        public readonly ShaderMaterial Surface=surface;
        public readonly Preset Fx=fx;
        public readonly V End=end;
        public double Age;
        public bool Landed;
    }

    public void Clear() {
        foreach(var shot in active)if(GodotObject.IsInstanceValid(shot.Node)) {
            shot.Node.Hide();shot.Node.QueueFree();
        }
        active.Clear();
    }

    static void Configure(ShaderMaterial surface,Preset fx) {
        surface.SetShaderParameter("tint",new Color(fx.Color));
        surface.SetShaderParameter("cryo",fx.Style==Motif.Frost);
        surface.SetShaderParameter("flame",fx.Style is Motif.Fire or Motif.Ember);
    }

    public bool Launch(Preset fx,V from,V to,double elapsed=0) {
        V delta=to-from;
        float length=delta.Length();
        if(fx.Path!=Delivery.Bolt || length<58 || active.Count>=12)return false;
        var layer=ui.Stage.GetParent<Control>();
        float scale=fx.Power;
        var rect=ui.RectAt(from.X,from.Y,1,1,Colors.White,layer);
        rect.Name="SpellFlight";rect.ZIndex=17;
        var surface=new ShaderMaterial{Shader=flight};rect.Material=surface;
        Configure(surface,fx);
        float bend=Math.Min(98,length*.19f)*(delta.Y>0?-1:1);
        var margin=new V(120*scale,Mathf.Abs(bend)+105*scale);
        rect.Size=margin*2+new V(length,0);rect.PivotOffset=margin;
        rect.Position=from-margin;rect.Rotation=delta.Angle();
        surface.SetShaderParameter("extent",rect.Size);
        surface.SetShaderParameter("distance_px",length);
        surface.SetShaderParameter("bend",bend);
        surface.SetShaderParameter("strength",scale);
        var shot=new Shot(rect,surface,fx,to);
        active.Add(shot);
        ui.Sound(fx.Style==Motif.Frost?"f1_ice_cast":fx.Style is Motif.Fire or Motif.Ember?"f1_fire_cast":"tab_in",-12);
        Sample(shot,elapsed);
        return true;
    }

    public void Advance(double seconds) {
        for(int i=active.Count-1;i>=0;i--) {
            var shot=active[i];
            if(!GodotObject.IsInstanceValid(shot.Node) || Sample(shot,seconds))active.RemoveAt(i);
        }
    }

    bool Sample(Shot shot,double dt) {
        shot.Age+=dt;
        var fx=shot.Fx;
        double since=shot.Age-fx.Flight;
        var rect=shot.Node;
        if(since>=.5) {rect.Hide();rect.QueueFree();return true;}
        if(since>=0 && !shot.Landed) {
            shot.Landed=true;
            rect.Name="SpellContact";rect.Rotation=0;rect.PivotOffset=V.Zero;
            rect.Size=V.One*(318*fx.Power);rect.Position=shot.End-rect.Size*.5f;
            shot.Surface.Shader=contact;
            Configure(shot.Surface,fx);
            if(fx.Style==Motif.Frost)ui.Sound("f1_ice_break",-10);
            else if(fx.Style is Motif.Fire or Motif.Ember)ui.Sound("f1_fire_break",-10);
        }
        shot.Surface.SetShaderParameter("progress",(float)(shot.Landed?since/.5:shot.Age/fx.Flight));
        return false;
    }
}
