using static Ember.Presentation.Palette;
using Ember.Precheck;
using Ember.Wire;
using Godot;
using V=Godot.Vector2;
using View=Ember.Wire.View;

namespace Ember.UI;

internal sealed partial class BattlePage
{
    Control PromptLayer(string title,string subtitle) {
        var layer=ui.RectAt(0,0,1600,900,new Color("0b0817ca"));
        layer.MouseFilter=Control.MouseFilterEnum.Stop;layer.ZIndex=50;
        if(clock!=null)clock.ZIndex=51;
        ui.Text(title,280,87,1040,99,65,Gold,layer,face:ui.Fonts.Title,outline:9);
        ui.Text(subtitle,300,188,1000,44,23,Ivory,layer,face:ui.Fonts.Bold,outline:4);
        return layer;
    }
    Button Offer(Control layer,int id,int slot,int count,bool animate) {
        float x=668+(slot-(count-1)*.5f)*310;
        var b=ui.Hit(x,272,264,374,parent:layer);
        prints.Face(cards[id],0,0,264,b);
        if(animate) {
            var entry=b.CreateTween().SetParallel().SetEase(Tween.EaseType.Out).SetTrans(Tween.TransitionType.Cubic);
            entry.TweenProperty(b,"position:y",272,.29).From(425f).SetDelay(.06*slot);
            entry.TweenProperty(b,"modulate:a",1,.21).From(0f).SetDelay(.06*slot);
        }
        b.MouseEntered+=()=>{b.Scale=V.One*1.04f;ui.Sound("in_game_hover",-19);};
        b.MouseExited+=()=>b.Scale=V.One;
        return b;
    }
    void Mulligan(View v) {
        var layer=PromptLayer("起手换牌",v.Active==v.Side?"你先手":"你后手 · 换牌后获得应急水晶");
        var offer=v.Players[v.Side].Hand;
        var confirm=ui.Btn("",632,735,336,81,()=>input.Submit(new(){Kind=Kind.Keep,Source=mulligan}),true,parent:layer);
        var label=ui.Text("",0,0,336,81,27,Ivory,confirm,face:ui.Fonts.Bold,outline:4);
        void Caption() => label.Text=mulligan==0?"全部保留":$"替换 {System.Numerics.BitOperations.PopCount((uint)mulligan)} 张";
        Caption();
        for(int i=0;i<offer.Count;i++) {
            int bit=1<<i;
            var b=Offer(layer,offer[i].Card,i,offer.Count,previous==null);
            var mark=ui.Group(0,0,264,374,b);
            ui.RectAt(5,6,254,362,new Color("160e1e91"),mark);
            ui.Art("UI/cross",37,84,190,190,mark);
            ui.Text("替换",0,379,264,53,27,Coral,mark,face:ui.Fonts.Bold,outline:5);
            mark.Visible=(mulligan&bit)!=0;
            b.Pressed+=()=>{
                mulligan^=bit;mark.Visible=(mulligan&bit)!=0;Caption();ui.Sound("tab_in");
                if(mark.Visible)mark.CreateTween().TweenProperty(mark,"scale",V.One,.14).From(V.One*1.32f);
            };
        }
    }
    void Choice(View v) {
        bool discover=v.Phase==ViewPhase.Discover;
        var layer=PromptLayer(cards[v.Skill].Name,discover?"选择一张牌":"选择一项效果");
        var options=BattleChecks.Moves(v,Kind.Choose);
        for(int i=0;i<options.Count;i++) {
            var c=options[i];
            if(discover) {
                var b=Offer(layer,c.Target,i,options.Count,true);
                if(v.OptionLabels.Count>i)ui.Text(v.OptionLabels[i],0,379,264,45,23,Gold,b,face:ui.Fonts.Bold,outline:4);
                b.Pressed+=()=>{ui.Sound("select");input.Submit(c);};
            } else {
                var grid=options.Count>2;
                var columns=grid?2:options.Count;
                var inRow=Math.Min(columns,options.Count-i/columns*columns);
                float x=583+(i%columns-(inRow-1)*.5f)*476;
                float y=grid?334+(i/columns)*132:400;
                ui.Btn(v.OptionLabels[i],x,y,434,104,()=>input.Submit(c),true,25,layer);
            }
        }
    }
}
