using Ember.Wire;
using Godot;
using static Ember.Presentation.Palette;
using V=Godot.Vector2;

namespace Ember.Presentation;

internal sealed class HitFeedback(IBattleSurface ui)
{
    readonly Shader fracture=GD.Load<Shader>("res://Presentation/Shaders/fracture.gdshader");
    readonly Dictionary<(int target,bool armor),int> rows=[];
    readonly List<Control> live=[];

    public void Clear() {
        foreach(var node in live)if(GodotObject.IsInstanceValid(node)){node.Hide();node.QueueFree();}
        live.Clear();rows.Clear();
    }
    public void Begin() {
        live.RemoveAll(node=>!GodotObject.IsInstanceValid(node));rows.Clear();
    }

    public void Show(Event e,V center,float speed=1,double delay=0) {
        bool armor=e.Type==EventType.Armor,block=e.Type==EventType.Block;
        if(!block && e.Value==0)return;
        var layer=ui.Stage.GetParent<Control>();
        if(armor || block) {
            var fx=ui.RectAt(center.X-166,center.Y-166,332,332,Colors.White,layer);
            fx.Name=armor?"ArmorImpact":"WardShards";fx.ZIndex=19;
            var material=new ShaderMaterial{Shader=fracture};fx.Material=material;
            material.SetShaderParameter("glass",armor?new Color("52c3ff"):Gold);
            material.SetShaderParameter("restore",armor && e.Value>0);
            fx.Hide();live.Add(fx);
            var pulse=fx.CreateTween().SetSpeedScale(speed);
            pulse.TweenCallback(Callable.From(fx.Show)).SetDelay(delay);
            pulse.TweenMethod(Callable.From<float>(u=>material.SetShaderParameter("progress",u)),0f,1f,.48);
            pulse.TweenCallback(Callable.From(fx.QueueFree));
        }
        var bucket=(e.Target,armor);
        int row=rows.GetValueOrDefault(bucket);rows[bucket]=row+1;
        int change=e.Type==EventType.Damage?-e.Value:e.Value;
        string text=block?"格挡":(change<0?"−":"+")+Math.Abs(change);
        var tint=armor?Aqua:block?Gold:change<0?new Color("ff7653"):Jade;
        var point=center+new V(armor?-76:0,-16-42*(row%3));
        point.Y=Math.Max(point.Y,69);
        var pop=ui.Impact(text,point,block?32:armor?43:51,tint,layer);
        pop.Name=armor?"ArmorDelta":block?"GuardDelta":"StatDelta";
        live.Add(pop);pop.ZIndex=22;pop.PivotOffset=new(69,45);pop.Modulate=Colors.Transparent;
        var tween=pop.CreateTween().SetSpeedScale(speed);
        tween.TweenProperty(pop,"modulate",Colors.White,.025).SetDelay(delay);
        tween.TweenProperty(pop,"scale",V.One,.11).From(V.One*1.48f).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
        tween.Parallel().TweenProperty(pop,"position:y",Math.Max(0,pop.Position.Y-50),.54);
        tween.Parallel().TweenProperty(pop,"modulate:a",0,.2).SetDelay(.34);
        tween.TweenCallback(Callable.From(pop.QueueFree));
    }
}
