using Ember.UI;
using Godot;

namespace Ember.Presentation;

internal sealed class EffectPool(UiSkin ui)
{
    readonly PackedScene template=GD.Load<PackedScene>("res://Presentation/Effects/Primitives/EffectPulse.tscn");
    readonly Stack<EffectPulse> idle=[];
    readonly List<(EffectPulse pulse,double born,double duration)> live=[];
    double time;
    public void Emit(Preset fx,Vector2 from,Vector2 to,bool launch=false,double life=.42,Vector2[]? targets=null) {
        if(live.Count>=32)return;
        if(!idle.TryPop(out var pulse)) {
            pulse=template.Instantiate<EffectPulse>();
            ui.Stage.GetParent().AddChild(pulse);
        }
        int density=ui.SimpleEffects?4:8+5*ui.Table.Quality;
        pulse.Begin(fx,from,to,launch,density,targets);
        live.Add((pulse,time,launch?fx.Flight:life));
    }
    public void Tick(double dt,bool skip=false) {
        time+=dt;
        for(int i=live.Count-1;i>=0;i--){
            var (pulse,born,duration)=live[i];
            float t=(float)((time-born)/duration);
            if(!skip && t<1){pulse.Sample(t);continue;}
            pulse.Hide();idle.Push(pulse);live.RemoveAt(i);
        }
    }
    public void Reset(){
        Tick(0,true);
        while(idle.TryPop(out var pulse))pulse.QueueFree();
    }
}
