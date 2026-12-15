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
    public void Reset()=>stage.Reset();
    public void Sync(View v,bool skip)=>stage.Sync(v,skip);
    public void PlayEvents(View v,View? before,Dictionary<int,V> positions,
                           Dictionary<int,Button> targets,Dictionary<int,Control> hand,
                           Action<Unit,Control,bool> Token) {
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
        var impacts=new Dictionary<int,int>();
        bool attacking=v.Events.Any(e=>e.Type=="attack");
        int drawn=0;
        foreach(var ev in v.Events) {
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
                        var at=piece.Root.Position;
                        var delta=new Vector3(forward.X,-forward.Y,0);
                        var lunge=piece.Root.CreateTween();
                        lunge.TweenProperty(piece.Root,"position",at-delta*.24f,.05);
                        lunge.TweenProperty(piece.Root,"position",BattleStage3D.Feet(stage.At(ev.Target))-delta*.65f+Vector3.Back*.72f,.095)
                            .SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.In);
                        lunge.TweenProperty(piece.Root,"position",at,.14).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                        lunge.TweenCallback(Callable.From(()=>piece.Play("Idle")));
                    }
                    source.ZIndex=12;
                    var strike=source.CreateTween();
                    strike.TweenProperty(source,"position",start-forward*24,.05);
                    strike.TweenProperty(source,"position",target.Position-forward*65,.095).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.In);
                    strike.TweenCallback(Callable.From(()=>ui.Sound("f1_general_attack_impact",-9)));
                    strike.TweenProperty(source,"position",start,.14).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                    strike.TweenCallback(Callable.From(()=>source.ZIndex=0));
                    break;
                case "damage" or "block" or "heal" when target!=null:
                    var center=target.Position+target.Size*.5f;
                    int row=impacts.GetValueOrDefault(ev.Target);impacts[ev.Target]=row+1;
                    var text=ev.Type switch {"block"=>"格挡","heal"=>"+"+ev.Value,_=>"−"+ev.Value};
                    var tint=ev.Type switch {"block"=>Aqua,"heal"=>Jade,_=>new Color("ff7755")};
                    var pop=ui.Text(text,center.X-85,center.Y-56-row*45,170,90,ev.Type=="block"?36:55,tint,face:ui.bold,outline:9);
                    pop.ZIndex=22;pop.PivotOffset=new(85,45);pop.Modulate=Colors.Transparent;
                    var fx=pop.CreateTween();fx.TweenInterval(attacking?.135:.025);
                    fx.TweenProperty(pop,"modulate",Colors.White,.036);
                    fx.Parallel().TweenProperty(pop,"scale",V.One,.11).From(V.One*1.52f);
                    fx.Parallel().TweenProperty(pop,"position:y",pop.Position.Y-51,.48);
                    fx.Parallel().TweenProperty(pop,"modulate:a",0,.19).SetDelay(.28);
                    fx.TweenCallback(Callable.From(pop.QueueFree));
                    if(row==0 && !attacking)ui.Sound("f1_general_attack_impact",-17);
                    break;
                case "summon" or "transform" when target!=null:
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
