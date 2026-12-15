using Ember.UI;
using Ember.Model;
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
        Card? print=null;
        var sheet=ui.Group(0,0,204,267,layer);
        flight=sheet;
        if(local) {
            if(!hand.TryGetValue(play.Index,out var source)){Clear();return;}
            start=source.Position+source.Size*.5f;angle=source.RotationDegrees;
            source.Hide();
            var slot=before.Players[before.Side].Hand[play.Index];
            print=cards[slot.Card] with{Cost=slot.Cost,Attack=slot.Attack,Health=slot.Health};
            flight.Name=$"Played{slot.Instance}";
            var board=next.Players[next.Side].Board;
            var arrival=next.Events.FirstOrDefault(e=>e.Type=="summon" && e.Value==slot.Card);
            int index=arrival==null?-1:board.ToList().FindIndex(u=>u.Id==arrival.Target);
            stop=index<0?new V(Math.Clamp(start.X,414,636),617):BattleStage3D.UnitCenter(true,index,board.Count);
            foreach(var (i,card) in hand) {
                if(i==play.Index)continue;
                var (at,rotation)=Fan(i<play.Index?i:i-1,hand.Count-1);
                var slide=card.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Sine).SetEase(Tween.EaseType.Out);
                slide.TweenProperty(card,"position",at,.18);
                slide.TweenProperty(card,"rotation_degrees",rotation,.18);
            }
        } else {
            start=new(795,-70);stop=new(142,370);angle=-16;
            if(!play.Concealed)print=cards[play.Card];
            sheet.Name=play.Concealed?"ConcealedPlay":"RivalPlay";
        }
        int suit=print?.Faction??next.Players[1-next.Side].Faction;
        bool summon=print?.Kind is "unit" or "location";
        var (model,image)=ui.Emboss(sheet,print,suit,false);
        var foil=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/release.gdshader")};
        var hue=print!=null && CardProfiles.BuiltIn.TryGetValue(print.Id,out var fx)?new Color(fx.Color):UiSkin.Accent(suit);
        foil.SetShaderParameter("hue",hue);foil.SetShaderParameter("summon",summon);
        image.Material=foil;
        ui.Sound("nextpage",-18);
        sheet.MouseFilter=Control.MouseFilterEnum.Ignore;
        sheet.ZIndex=16;sheet.Position=start-sheet.Size*.5f;
        sheet.RotationDegrees=angle;
        var move=sheet.CreateTween();
        move.TweenMethod(Callable.From<float>(t=>{
            float u=1-Mathf.Pow(1-t,2.5f);
            sheet.Position=start.Lerp(stop,u)-sheet.Size*.5f+V.Up*36*Mathf.Sin(t*Mathf.Pi);
            sheet.RotationDegrees=angle*(1-u)+(local?6:-5)*Mathf.Sin(t*Mathf.Pi);
            sheet.Scale=V.One*(local?1+.16f*Mathf.Sin(t*Mathf.Pi):.54f+.79f*u);
            model.Rotation=new((local?-.39f:.32f)*(1-u),(local?.55f:-1.26f)*(1-u)+.12f,.085f*(1-u));
            foil.SetShaderParameter("glint",t);
        }),0f,1f,local?.165:.29);
        if(!local)move.TweenInterval(.58);
        move.TweenMethod(Callable.From<float>(u=>{
            var drift=local && summon?V.Zero:new V(local?52:-68,-56)*u*u;
            sheet.Position=stop-sheet.Size*.5f+drift;
            sheet.RotationDegrees=(local?8:-14)*u*u;
            sheet.Scale=V.One*(1-u*u*(summon?.68f:.22f))*(local?1:1.33f);
            model.Rotation=new(-.44f*u,.12f+(local?1:-1)*u*u*.78f,0);
            foil.SetShaderParameter("phase",u);
        }),0f,1f,local?.17:.21);
        move.TweenCallback(Callable.From(sheet.QueueFree));
    }
}
