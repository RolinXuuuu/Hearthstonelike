using Ember.Wire;
using Godot;
using View=Ember.Wire.View;
using V=Godot.Vector2;

namespace Ember.Presentation;

internal sealed class BattleAnimation(IBattleSurface ui,IBattleHud hud)
{
    readonly BattleStage3D stage=new(ui);
    public BattleStage3D Stage=>stage;
    readonly EffectRegistry registry=new();
    readonly EffectPool pool=new(ui);
    readonly List<(double start,double span,Action<float> apply)> tracks=[];
    readonly HitFeedback hits=new(ui);
    readonly SpellArc bolts=new(ui);
    readonly StrikeWake wake=new();
    readonly Metamorphosis change=new();
    readonly HashSet<int> jolts=[];
    readonly HashSet<int> departing=[];
    readonly List<Control> floating=[];
    readonly HashSet<(string,int)> soundBatches=[];
    EffectSequence? sequence;
    View frame=null!;
    double time,rate;
    int next,drawn;
    public void Reset() {Cancel();stage.Reset();pool.Reset();}
    public void Cancel() {
        change.Clear();
        sequence=null;tracks.Clear();pool.Tick(0,true);hits.Clear();bolts.Clear();wake.Clear();
        foreach(var p in floating)if(GodotObject.IsInstanceValid(p)){p.Hide();p.QueueFree();}
        floating.Clear();
        if(GodotObject.IsInstanceValid(stage.World))stage.World.GetCamera3D().Position=new(0,0,16);
    }
    public void Sync(View v,bool skip) {
        if(skip)Cancel();
        stage.Sync(v,skip);
    }
    public bool Start(View v) {
        var plan=new EffectSequence(v,registry);
        if(plan.Cues.Count==0)return false;
        sequence=plan;frame=v;time=next=drawn=0;
        rate=Math.Max(1,plan.Duration/1.55);
        departing.Clear();jolts.Clear();hits.Begin();soundBatches.Clear();
        foreach(var c in plan.Cues)if(c.Beat==Beat.Depart)departing.Add(c.Target);
        return true;
    }
    // The last critical cue releases input. Fading effects may live past that point.
    public bool Tick(double dt,bool skip,int queued) {
        if(skip){bool wasPlaying=sequence!=null;Cancel();return wasPlaying;}
        change.Tick(sequence==null?dt:dt*rate);
        if(sequence==null){pool.Tick(dt);bolts.Advance(dt);wake.Advance(dt);return false;}
        rate=Math.Max(rate,1+Math.Min(queued,4)*.38);
        double advance=dt*rate;
        time+=advance;pool.Tick(advance);bolts.Advance(advance);wake.Advance(advance);
        while(next<sequence.Cues.Count && sequence.Cues[next].At<=time)Fire(sequence.Cues[next++]);
        for(int i=tracks.Count-1;i>=0;i--) {
            var (start,span,apply)=tracks[i];
            if(time<start)continue;
            float u=(float)Math.Min(1,(time-start)/span);
            apply(u);
            if(u>=1)tracks.RemoveAt(i);
        }
        if(time<sequence.Duration)return false;
        tracks.Clear();sequence=null;
        foreach(var a in stage.Entities)if(stage.Get(a) is {} actor) {
            actor.Surface.SetShaderParameter("flash",0f);
            if(!departing.Contains(a))actor.Play("Idle");
        }
        stage.World.GetCamera3D().Position=new(0,0,16);
        floating.RemoveAll(p=>!GodotObject.IsInstanceValid(p) || p.GetParent()==ui.Stage);
        return true;
    }
    void Fire(Cue c) {
        var e=c.Event;
        var source=stage.Get(c.Origin);var target=stage.Get(c.Target);
        var point=stage.At(c.Target);float speed=(float)rate;
        void Sound(string id,float volume=-14) {
            if(soundBatches.Add((id,e.BatchId)))ui.Sound(id,volume);
        }
        switch(c.Beat) {
            case Beat.Launch when e.Type==EventType.Attack && source!=null: {
                Sound("f1_general_attack_swing");source.Play("Attack",speed);
                if(!ui.SimpleEffects)wake.Start(stage.World,stage.At(c.Origin),point,source.Card,.50,time-c.At);
                var start=source.Root.Position;
                var dir=(BattleStage3D.Feet(point)-start).Normalized();
                var end=BattleStage3D.Feet(point)-dir*1.05f+Vector3.Back*.72f;
                bool dies=departing.Contains(c.Origin);
                tracks.Add((c.At,.50,u=>{
                    var pos=u switch {
                        <.2f=>start-dir*u,
                        <.46f=>(start-dir*.2f).Lerp(end,Mathf.Pow((u-.2f)/.26f,2)),
                        _ when dies=>end,
                        _=>end.Lerp(start,Mathf.Sin((u-.46f)/.54f*Mathf.Pi*.5f))};
                    source.Root.Position=pos;
                    hud.Move(c.Origin,stage.At(c.Origin)+BattleStage3D.Pixel(pos-start)-new V(800,450));
                }));
                break;
            }
            case Beat.Launch: {
                if(!departing.Contains(c.Origin))source?.Play("Cast",speed);
                var from=departing.Contains(c.Origin)?stage.At(c.Origin):stage.Socket(c.Origin,"Cast");
                if(!ui.SimpleEffects && c.Origin!=c.Target && bolts.Launch(c.Fx,from,point,time-c.At))break;
                var rain=c.Fx.Path==Delivery.Rain ? sequence!.Cues
                    .Where(x=>x.Event.CauseId==e.CauseId && x.Event.Type is EventType.Damage or EventType.Block)
                    .Select(x=>stage.At(x.Target)).Distinct().ToArray() : null;
                pool.Emit(c.Fx,from,point,true,targets:rain);Sound("tab_in",-17);break;
            }
            case Beat.Impact: {
                hud.Impact(c.Target,e);
                if(e.Type is EventType.StatusRemove or EventType.StatusAdd)target?.UpdateFlags(e.Value,e.Type==EventType.StatusAdd);
                if(e.Type==EventType.StatusRemove && e.Value==(int)UnitFlag.Shield)break;
                if(e.Type==EventType.Armor) {
                    if(e.Value<0){target?.Play("Block",speed);Sound("f1_general_attack_impact",-13);}
                    hits.Show(e,point,speed);break;
                }
                if(e.Type is EventType.Damage or EventType.Block or EventType.Heal) {
                    if(e.Type==EventType.Heal && e.Value==0)break;
                    if(target!=null) {
                        if(e.Type!=EventType.Heal && !(c.Origin==c.Target && c.Fx.Style==Motif.Strike))
                            target.Play(e.Type==EventType.Block?"Block":"Hit",speed);
                        float strength=e.Type==EventType.Block?.13f:c.Fx.Style==Motif.Strike?.28f:.67f;
                        tracks.Add((c.At,.115,u=>target.Surface.SetShaderParameter("flash",strength*(1-u))));
                    }
                    if(e.Type!=EventType.Heal && (ui.SimpleEffects || c.Fx.Path!=Delivery.Bolt ||
                       c.Fx.Style is not (Motif.Fire or Motif.Frost or Motif.Ember)))Sound("f1_general_attack_impact",-10);
                    if(!ui.ReduceShake && e.Type==EventType.Damage && e.Value>=3 && jolts.Add(c.Target)) {
                        var camera=stage.World.GetCamera3D();
                        tracks.Add((c.At,.12,u=>camera.Position=new(.045f*Mathf.Sin(19*u)*(1-u),.025f*Mathf.Sin(23*u)*(1-u),16)));
                    }
                    if(c.Origin==c.Target && c.Fx.Style==Motif.Strike)point=stage.Socket(c.Origin,"Impact");
                }
                if(e.Type is EventType.Block or EventType.Damage or EventType.Heal or EventType.PowerDelta or EventType.LifeDelta)hits.Show(e,point,speed);
                if(e.Type!=EventType.Block && c.Fx.Style!=Motif.Strike && (ui.SimpleEffects || c.Fx.Path!=Delivery.Bolt || c.Target==c.Origin))pool.Emit(c.Fx,point,point);
                break;
            }
            case Beat.Depart: {
                hud.Depart(c.Target);
                if(target!=null){
                    target.Play("Death",speed*1.33f);
                    if(c.Fx.Style==Motif.Shatter)target.Flags(8);
                    tracks.Add((c.At,.30,u=>target.Surface.SetShaderParameter("ash",u*1.28f)));
                }
                Sound("cardburn");var death=stage.Socket(c.Target,"Impact");
                pool.Emit(c.Fx,death,death,life:.54);break;
            }
            case Beat.Change: {
                if(target==null)break;
                int previous=target.Card,flags=target.CurrentFlags;
                var current=stage.Change(frame,c.Target,e.Value);
                change.Start(stage.World,c.Target,previous,flags,current,time-c.At,ui.SimpleEffects);
                Sound("f1_transmute",-11);
                if(ui.SimpleEffects)current.Play("Spawn",speed*1.6f);
                break;
            }
            case Beat.Arrive: {
                int side=e.Type==EventType.Summon?e.Source-1:frame.Players[0].Board.Any(u=>u.Id==c.Target)?0:1;
                if(side is not (0 or 1))break;
                var a=stage.Spawn(frame,side,c.Target,e.Value,c.Origin);
                a.Play("Spawn",speed*1.6f);
                var scale=a.Root.Scale;
                tracks.Add((c.At,.213,u=>{
                    if(stage.Get(c.Target)==a)a.Root.Scale=scale*(.13f+.87f*u+.31f*Mathf.Sin(u*Mathf.Pi));
                }));
                var pos=stage.At(c.Target);
                pool.Emit(c.Fx,pos,pos);Sound("tab_in");break;
            }
            case Beat.Draw: {
                if(e.Source is not (1 or 2))break;
                bool mine=e.Source==frame.Side+1;
                var start=new V(1450,mine?514:136);
                if(e.Type==EventType.Burn){pool.Emit(c.Fx,start,start+new V(44,59));Sound("cardburn");break;}
                var back=ui.Sleeve(frame.Players[e.Source-1].Faction,start.X,start.Y,90,123);
                back.PivotOffset=new(45,61);back.ZIndex=18;floating.Add(back);
                var end=mine?new V(810+Math.Min(4,hud.HandCount+drawn++)*63,755):new V(800,-93);
                tracks.Add((c.At,.22,u=>{
                    back.Position=start.Lerp(end,u)+V.Up*Mathf.Sin(Mathf.Pi*u)*69;
                    back.Scale=new(Math.Max(.03f,Mathf.Abs(Mathf.Cos(u*Mathf.Pi))),1);
                    back.Modulate=new Color(1,1,1,Math.Min(1,(1-u)*5));
                }));Sound("nextpage",-16);break;
            }
            case Beat.Reveal:
                var slot=stage.At(e.Source)+new V(-105,-38);
                pool.Emit(c.Fx,slot,slot);Sound("select");break;
            case Beat.Turn:if(c.Origin==frame.Side+1)Sound("yourturn_2");break;
        }
    }
}
