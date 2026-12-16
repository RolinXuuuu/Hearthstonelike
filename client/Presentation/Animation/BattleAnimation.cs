using Ember.Wire;
using Ember.UI;
using Godot;
using static Ember.UI.UiSkin;
using V=Godot.Vector2;
using View=Ember.Wire.View;

namespace Ember.Presentation;

internal sealed class BattleAnimation(UiSkin ui)
{
    readonly BattleStage3D stage=new(ui);
    public BattleStage3D Stage=>stage;
    readonly HitFeedback hits=new(ui);
    readonly SpellArc bolts=new(ui);
    readonly StrikeWake wake=new();
    readonly Metamorphosis change=new();
    public void Reset(){change.Clear();bolts.Clear();hits.Clear();wake.Clear();stage.Reset();}
    public void Sync(View v,bool skip){if(skip){change.Clear();bolts.Clear();hits.Clear();wake.Clear();}stage.Sync(v,skip);}
    public void Tick(double dt){change.Tick(dt);bolts.Advance(dt);wake.Advance(dt);}
    public double Launch(View before,View v) {
        var cast=v.Events.FirstOrDefault(e=>e.Type is "play" or "cast" && e.Target!=0);
        if(cast==null && before.Actor is 0 or 1 && !before.Players[before.Actor].PowerUsed && v.Players[before.Actor].PowerUsed &&
           v.Events.FirstOrDefault(e=>e.Type is "damage" or "block" or "armor") is {} hit)
            cast=new Event{Source=before.Actor+1,Target=hit.Target,Value=v.Players[before.Actor].PowerId};
        if(cast==null || !CardProfiles.BuiltIn.TryGetValue(cast.Value,out var fx) || cast.Target==cast.Source ||
            !bolts.Launch(fx,stage.Socket(cast.Source,"Cast"),stage.At(cast.Target)))return 0;
        if(stage.Get(cast.Source) is {} actor) {
            actor.Play("Cast");
            var release=actor.Root.CreateTween();release.TweenInterval(fx.Flight);
            release.TweenCallback(Callable.From(()=>actor.Play("Idle")));
        }
        return fx.Flight;
    }
    public void PlayEvents(View v,View? before,Dictionary<int,V> positions,
                           Dictionary<int,Button> targets,Dictionary<int,Control> hand,
                           Action<Unit,Control,bool> Token,bool landed) {
        if(v.Events.Count==0)return;
        // 退场单位只保留表现节点，不进入当前快照的交互列表。
        var pieces=targets.ToDictionary(p=>p.Key,p=>(Control)p.Value);
        if(before!=null)foreach(var u in before.Players.SelectMany(p=>p.Board)) {
            if(pieces.ContainsKey(u.Id) || !positions.TryGetValue(u.Id,out var pos))continue;
            var token=ui.Group(pos.X,pos.Y,130,154);token.ZIndex=8;
            Token(u,token,false);pieces[u.Id]=token;
            var exit=token.CreateTween().SetParallel();
            exit.TweenProperty(token,"modulate:a",0,.19).SetDelay(.17);
            exit.TweenProperty(token,"scale",V.One*.45f,.19).SetDelay(.17);
            exit.Chain().TweenCallback(Callable.From(token.QueueFree));
        }
        hits.Begin();
        var impacts=new HashSet<int>();
        bool attacking=v.Events.Any(e=>e.Type=="attack");
        int drawn=0;
        foreach(var ev in ImpactEvents.Visible(v.Events)) {
            var source=pieces.GetValueOrDefault(ev.Source);
            var target=pieces.GetValueOrDefault(ev.Target);
            bool ours=ev.Source==v.Side+1;
            switch(ev.Type) {
                case "attack" when source!=null && target!=null:
                    ui.Sound("f1_general_attack_swing");
                    var start=source.Position;
                    var forward=(target.Position-start).Normalized();
                    if(stage.Get(ev.Source) is {} piece) {
                        piece.Play("Attack");
                        wake.Start(stage.World,stage.At(ev.Source),stage.At(ev.Target),piece.Card,.50);
                        var at=piece.Root.Position;
                        var delta=new Vector3(forward.X,-forward.Y,0);
                        var lunge=piece.Root.CreateTween();
                        lunge.TweenProperty(piece.Root,"position",at-delta*.20f,.10);
                        lunge.TweenProperty(piece.Root,"position",BattleStage3D.Feet(stage.At(ev.Target))-delta*1.05f+Vector3.Back*.72f,.13)
                            .SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.In);
                        lunge.TweenProperty(piece.Root,"position",at,.27).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                        lunge.TweenCallback(Callable.From(()=>piece.Play("Idle")));
                    }
                    source.ZIndex=12;
                    var strike=source.CreateTween();
                    strike.TweenProperty(source,"position",start-forward*20,.10);
                    strike.TweenProperty(source,"position",target.Position+(target.Size-source.Size)*.5f-forward*105,.13).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.In);
                    strike.TweenCallback(Callable.From(()=>ui.Sound("f1_general_attack_impact",-9)));
                    strike.TweenProperty(source,"position",start,.27).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                    strike.TweenCallback(Callable.From(()=>source.ZIndex=0));
                    break;
                case "damage" or "block" or "heal" or "armor" or "power_delta" or "life_delta" when target!=null:
                    var center=target.Position+target.Size*.5f;
                    hits.Show(ev,center,delay:attacking?.23:.025);
                    if((ev.Type is "damage" or "block" || ev.Type=="armor" && ev.Value<0) && stage.Get(ev.Target) is {} leader) {
                        var recoil=leader.Root.CreateTween();
                        recoil.TweenInterval(attacking?.23:.025);
                        recoil.TweenCallback(Callable.From(()=>leader.Play(ev.Type=="damage"?"Hit":"Block")));
                    }
                    if(!attacking && !landed && impacts.Add(ev.Target) && (ev.Type is "damage" or "block" || ev.Value<0))
                        ui.Sound("f1_general_attack_impact",-17);
                    break;
                case "transform" when before!=null && stage.Get(ev.Target) is {} into && into.Card==ev.Value:
                    var previous=before.Players.SelectMany(p=>p.Board).FirstOrDefault(u=>u.Id==ev.Target);
                    if(previous==null)break;
                    change.Start(stage.World,ev.Target,previous.Card,previous.Flags,into);
                    ui.Sound("f1_transmute",-11);
                    break;
                case "summon" when target!=null:
                    stage.Get(ev.Target)?.Play("Spawn");
                    target.CreateTween().TweenProperty(target,"scale",V.One,.24).From(V.One*1.36f)
                        .SetTrans(Tween.TransitionType.Back).SetEase(Tween.EaseType.Out);
                    ui.Sound("tab_in");break;
                case "draw":
                    var back=ui.Sleeve(v.Players[ev.Source-1].Faction,1450,ours?514:136,90,118);back.ZIndex=18;
                    var end=ours && hand.Count>0?hand[hand.Count-1].Position+new V(25,28):new V(804,-90);
                    var draw=back.CreateTween();draw.TweenInterval(Math.Min(.12,.055*drawn++));
                    draw.TweenProperty(back,"position",end,.25).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                    draw.Parallel().TweenProperty(back,"modulate:a",0,.08).SetDelay(.17);
                    draw.TweenCallback(Callable.From(back.QueueFree));ui.Sound("nextpage",-16);break;
                case "burn" or "death":ui.Sound("cardburn",-15);break;
                case "turn" when ours:ui.Sound("yourturn_2");break;
            }
        }
    }
}
