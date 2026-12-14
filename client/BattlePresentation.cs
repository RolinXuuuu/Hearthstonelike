using Ember.Wire;
using Godot;
using V=Godot.Vector2;
using View=Ember.Wire.View;

namespace Ember;

public partial class Main
{
    Control PromptLayer(string title,string subtitle) {
        var layer=RectAt(0,0,1600,900,new Color("0b0817ca"));
        layer.MouseFilter=MouseFilterEnum.Stop;layer.ZIndex=50;
        if(clock!=null)clock.ZIndex=51;
        Text(title,280,87,1040,99,65,Gold,layer,face:titleFont,outline:9);
        Text(subtitle,300,188,1000,44,23,Ivory,layer,face:bold,outline:4);
        return layer;
    }
    Button Offer(Control layer,int id,int slot,int count,bool animate) {
        float x=668+(slot-(count-1)*.5f)*310;
        var b=Hit(x,272,264,374,parent:layer);
        Face(cards[id],0,0,264,b);
        if(animate) {
            var entry=b.CreateTween().SetParallel().SetEase(Tween.EaseType.Out).SetTrans(Tween.TransitionType.Cubic);
            entry.TweenProperty(b,"position:y",272,.29).From(425f).SetDelay(.06*slot);
            entry.TweenProperty(b,"modulate:a",1,.21).From(0f).SetDelay(.06*slot);
        }
        b.MouseEntered+=()=>{b.Scale=V.One*1.04f;Sound("in_game_hover",-19);};
        b.MouseExited+=()=>b.Scale=V.One;
        return b;
    }
    void Mulligan(View v) {
        var layer=PromptLayer("起手换牌",v.Active==v.Side?"你先手":"你后手 · 首回合额外获得 1 点能量");
        var offer=v.Players[v.Side].Hand;
        var confirm=Btn("",632,735,336,81,()=>Submit(new(){Kind=Kind.Keep,Source=mulligan}),true,parent:layer);
        var label=Text("",0,0,336,81,27,Ivory,confirm,face:bold,outline:4);
        void Caption() => label.Text=mulligan==0?"全部保留":$"替换 {System.Numerics.BitOperations.PopCount((uint)mulligan)} 张";
        Caption();
        for(int i=0;i<offer.Count;i++) {
            int bit=1<<i;
            var b=Offer(layer,offer[i],i,offer.Count,previous==null);
            var mark=Group(0,0,264,374,b);
            RectAt(5,6,254,362,new Color("160e1e91"),mark);
            Art("UI/cross",37,84,190,190,mark);
            Text("替换",0,379,264,53,27,Coral,mark,face:bold,outline:5);
            mark.Visible=(mulligan&bit)!=0;
            b.Pressed+=()=>{
                mulligan^=bit;mark.Visible=(mulligan&bit)!=0;Caption();Sound("tab_in");
                if(mark.Visible)mark.CreateTween().TweenProperty(mark,"scale",V.One,.14).From(V.One*1.32f);
            };
        }
    }
    void Choice(View v) {
        bool discover=v.Phase=="discover";
        var layer=PromptLayer(cards[v.Skill].Name,discover?"选择一张牌":"选择一项效果");
        var options=v.Legal.Where(c=>c.Kind==Kind.Choose).ToArray();
        for(int i=0;i<options.Length;i++) {
            var c=options[i];
            if(discover) {
                var b=Offer(layer,c.Target,i,options.Length,true);
                b.Pressed+=()=>{Sound("select");Submit(c);};
            } else {
                float x=583+(i-(options.Length-1)*.5f)*476;
                Btn(v.OptionLabels[i],x,400,434,104,()=>Submit(c),true,25,layer);
            }
        }
    }
    void PlayEvents(View v,View? before,Dictionary<int,V> positions) {
        if(v.Events.Count==0)return;
        // 退场单位只保留表现节点，不进入当前快照的交互列表。
        var pieces=targets.ToDictionary(p=>p.Key,p=>(Control)p.Value);
        if(before!=null)foreach(var u in before.Players.SelectMany(p=>p.Board)) {
            if(pieces.ContainsKey(u.Id) || !positions.TryGetValue(u.Id,out var pos))continue;
            var token=Group(pos.X,pos.Y,130,154);token.ZIndex=8;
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
                    Sound("f1_general_attack_swing");
                    var start=source.Position;
                    var forward=(target.Position-start).Normalized();
                    source.ZIndex=12;
                    var strike=source.CreateTween();
                    strike.TweenProperty(source,"position",start-forward*24,.05);
                    strike.TweenProperty(source,"position",target.Position-forward*65,.095).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.In);
                    strike.TweenCallback(Callable.From(()=>Sound("f1_general_attack_impact",-9)));
                    strike.TweenProperty(source,"position",start,.14).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                    strike.TweenCallback(Callable.From(()=>source.ZIndex=0));
                    break;
                case "damage" or "block" or "heal" when target!=null:
                    var center=target.Position+target.Size*.5f;
                    int row=impacts.GetValueOrDefault(ev.Target);impacts[ev.Target]=row+1;
                    var text=ev.Type switch {"block"=>"格挡","heal"=>"+"+ev.Value,_=>"−"+ev.Value};
                    var tint=ev.Type switch {"block"=>Aqua,"heal"=>Jade,_=>new Color("ff7755")};
                    var pop=Text(text,center.X-85,center.Y-56-row*45,170,90,ev.Type=="block"?36:55,tint,face:bold,outline:9);
                    pop.ZIndex=22;pop.PivotOffset=new(85,45);pop.Modulate=Colors.Transparent;
                    var fx=pop.CreateTween();fx.TweenInterval(attacking?.135:.025);
                    fx.TweenProperty(pop,"modulate",Colors.White,.036);
                    fx.Parallel().TweenProperty(pop,"scale",V.One,.11).From(V.One*1.52f);
                    fx.Parallel().TweenProperty(pop,"position:y",pop.Position.Y-51,.48);
                    fx.Parallel().TweenProperty(pop,"modulate:a",0,.19).SetDelay(.28);
                    fx.TweenCallback(Callable.From(pop.QueueFree));
                    if(row==0 && !attacking)Sound("f1_general_attack_impact",-17);
                    break;
                case "summon" or "transform" when target!=null:
                    target.CreateTween().TweenProperty(target,"scale",V.One,.24).From(V.One*1.36f)
                        .SetTrans(Tween.TransitionType.Back).SetEase(Tween.EaseType.Out);
                    Sound("tab_in");break;
                case "draw":
                    var back=Art(CardBack(v.Players[ev.Source-1].Faction),1450,ours?514:136,90,118);back.ZIndex=18;
                    var end=ours && hand.Count>0?hand[hand.Count-1].Position+new V(25,28):new V(804,-90);
                    var draw=back.CreateTween();draw.TweenInterval(Math.Min(.12,.055*drawn++));
                    draw.TweenProperty(back,"position",end,.25).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                    draw.Parallel().TweenProperty(back,"modulate:a",0,.08).SetDelay(.17);
                    draw.TweenCallback(Callable.From(back.QueueFree));Sound("nextpage",-16);break;
                case "burn" or "death":Sound("cardburn",-15);break;
                case "turn" when ours:Sound("yourturn_2");break;
            }
        }
    }
}
