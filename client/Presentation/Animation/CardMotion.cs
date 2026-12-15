using Ember.UI;
using Ember.Wire;
using Godot;
using V=Godot.Vector2;
using View=Ember.Wire.View;

namespace Ember.Presentation;

internal sealed class CardMotion(UiSkin ui,BattleCards cards)
{
    Control? flight;
    public int Submitted {get;set;}

    public static (V position,float angle) Fan(int i,int count) {
        float stride=Math.Min(146,585f/Math.Max(count-1,1));
        float offset=i-(count-1)*.5f;
        return (new(704+stride*offset,735+offset*offset*1.65f),offset*3.2f);
    }

    public void Clear() {
        Submitted=0;
        if(GodotObject.IsInstanceValid(flight)){flight!.Hide();flight.QueueFree();}
        flight=null;
    }

    public void Play(View before,View next,Dictionary<int,Control> hand) {
        var play=PlayedCard.Find(before,next,Submitted);
        Submitted=0;
        if(play==null)return;
        Clear();
        var layer=ui.Stage.GetParent<Control>();
        V start,stop;
        float angle;
        bool local=play.Local;
        if(local) {
            if(!hand.TryGetValue(play.Index,out var source))return;
            start=source.Position+source.Size*.5f;angle=source.RotationDegrees;
            source.Hide();
            var slot=before.Players[before.Side].Hand[play.Index];
            var print=cards[slot.Card] with{Cost=slot.Cost,Attack=slot.Attack,Health=slot.Health};
            flight=ui.Face(print,0,0,159,layer);
            flight.Name=$"Played{slot.Instance}";
            var board=next.Players[next.Side].Board;
            var summon=next.Events.FirstOrDefault(e=>e.Type=="summon" && e.Value==slot.Card);
            int index=summon==null?-1:board.ToList().FindIndex(u=>u.Id==summon.Target);
            stop=index<0?new V(Math.Clamp(start.X,414,636),617):BattleStage3D.UnitCenter(true,index,board.Count);
            foreach(var (i,card) in hand) {
                if(i==play.Index)continue;
                var (at,rotation)=Fan(i<play.Index?i:i-1,hand.Count-1);
                var slide=card.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Sine).SetEase(Tween.EaseType.Out);
                slide.TweenProperty(card,"position",at,.18);
                slide.TweenProperty(card,"rotation_degrees",rotation,.18);
            }
        } else {
            start=new(795,-70);stop=new(124,370);angle=-16;
            if(play.Concealed) {
                flight=ui.Group(0,0,159,224,layer);
                ui.Sleeve(next.Players[1-next.Side].Faction,0,0,159,224,flight);
                flight.Name="ConcealedPlay";
            } else {
                flight=ui.Face(cards[play.Card],0,0,159,layer);
                flight.Name="RivalPlay";
            }
        }
        ui.Sound("nextpage",-18);
        var sheet=flight;
        sheet.MouseFilter=Control.MouseFilterEnum.Ignore;
        sheet.ZIndex=16;sheet.Position=start-sheet.Size*.5f;
        sheet.RotationDegrees=angle;
        var move=sheet.CreateTween();
        move.TweenMethod(Callable.From<float>(t=>{
            float u=1-Mathf.Pow(1-t,2.5f);
            sheet.Position=start.Lerp(stop,u)-sheet.Size*.5f+V.Up*36*Mathf.Sin(t*Mathf.Pi);
            sheet.RotationDegrees=angle*(1-u)+(local?6:-5)*Mathf.Sin(t*Mathf.Pi);
            sheet.Scale=V.One*(local?1+.08f*Mathf.Sin(t*Mathf.Pi):.54f+.79f*u);
        }),0f,1f,local?.145:.21);
        if(!local)move.TweenInterval(.57);
        move.TweenMethod(Callable.From<float>(u=>{
            sheet.Position=stop-sheet.Size*.5f+new V(local?52:-68,-56)*u*u;
            sheet.RotationDegrees=(local?11:-16)*u*u;
            sheet.Scale=new V(1-u*.72f,1-u*.61f)*(local?1:1.33f);
            sheet.Modulate=new Color(1+.68f*u,1+.44f*u,1+.13f*u,1-u*u);
        }),0f,1f,local?.135:.16);
        move.TweenCallback(Callable.From(sheet.QueueFree));
    }
}
