using Ember.Controls;
using Ember.Model;
using Ember.Precheck;
using Ember.Presentation;
using Ember.Wire;
using Godot;
using static Ember.UI.UiSkin;
using Cmd=Ember.Wire.Command;
using View=Ember.Wire.View;

namespace Ember.UI;

internal sealed partial class BattlePage
{
    readonly UiSkin ui;
    readonly BattleCards cards;
    readonly BattleInput input;
    readonly BattleAnimation animation;
    readonly Action backToHome;
    readonly Dictionary<int,Button> targets=[];
    readonly Dictionary<int,Control> hand=[];
    readonly List<int> history=[];
    View? previous;
    Label? clock;
    int mulligan;
    double countdown;
    bool training;
    string code="";

    public BattlePage(UiSkin ui,IReadOnlyDictionary<int,Card> defaults,Func<bool> ready,Action<Cmd> submit,Action back) {
        this.ui=ui;
        cards=new BattleCards(defaults);
        input=new BattleInput(ui,targets,ready,submit);
        animation=new BattleAnimation(ui);
        backToHome=back;
    }
    public void Reset() {
        cards.Reset();
        input.ClearFocus();targets.Clear();hand.Clear();history.Clear();
        previous=null;clock=null;mulligan=0;
    }
    public void Accept(Reply reply) {
        if(reply.Token!="") Reset();
        cards.Accept(reply);
        code=reply.Room;training=reply.Training;
        countdown=(reply.View?.RemainingMs??0)/1000.0;
    }
    public void Tick(double delta) {
        countdown=Math.Max(0,countdown-delta);
        if(GodotObject.IsInstanceValid(clock)) {
            clock!.Text=$"{(int)Math.Ceiling(countdown)}";
            clock.AddThemeColorOverride("font_color",countdown<=10?Coral:Ivory);
        }
    }
    public void CancelSelection()=>input.ClearFocus();
    public void Handle(InputEventMouse mouse,Vector2 point)=>input.Handle(mouse,point);
    void Concede() {
        input.ClearFocus();
        ui.Confirm("确认认输？","认输",()=>input.Submit(new Cmd{Kind=Kind.Concede}));
    }

    public void Show(View v,bool skip) {
        var before=previous;
        var positions=targets.ToDictionary(pair=>pair.Key,pair=>pair.Value.Position);
        input.ClearFocus();targets.Clear();hand.Clear();ui.Screen("board");
        var mine=v.Players[v.Side]; int other=1-v.Side;
        bool over=v.Phase=="over", myTurn=v.Actor==v.Side, keep=v.Phase=="mulligan";
        if(!keep)mulligan=0;
        var table=ui.Art(mine.Faction==2?"World/frost":"World/sunstone",0,0,1600,900);
        var surface=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/table.gdshader")};
        surface.SetShaderParameter("frost",mine.Faction==2);table.Material=surface;
        for(int i=0;i<v.Players[other].HandCount;i++) {
            var gap=i-(v.Players[other].HandCount-1)*.5f;
            var back=ui.Art(CardBack(v.Players[other].Faction),748+gap*62,-86-gap*gap*.93f,104,137);
            back.PivotOffset=new(52,68);back.RotationDegrees=-gap*5;
        }
        DrawSide(v,other);DrawSide(v,v.Side);
        ui.Plate(14,16,212,78,Ink,lip:5);
        ui.Text(training?"陪练对局":$"房间 {code}",20,21,198,34,21,Gold,face:ui.bold);
        ui.Text(keep?"起手阶段":$"第 {v.Turn} 回合",20,53,198,31,17,Dim);
        var concede=ui.Tool("flag","认输",1524,21,55,Concede);
        Disable(concede,over);
        if(v.Legal.Count==1 && v.Legal[0].Kind==Kind.End) ui.Shadow(1361,359,214,78,glow:Jade,blur:15);
        var end=ui.Btn(myTurn?"结束回合":"对手回合",1361,359,214,78,()=>input.Submit(new Cmd{Kind=Kind.End}),myTurn,24);
        Disable(end,!v.Legal.Any(c=>c.Kind==Kind.End));
        ui.Plate(1410,290,116,58,Ink,cut:22,lip:4);ui.Icon("hourglass",1425,306,26);
        clock=ui.Text("",1450,287,65,60,27,face:ui.digits,outline:3);
        ui.Note=ui.Text(v.Players[other].Connected?"":"对手暂时离线",459,376,682,44,21,Gold,face:ui.bold,outline:5);
        bool fresh=before==null||v.Version>before.Version;
        if(fresh)foreach(var ev in v.Events)if(ev.Type is "play" or "reveal")history.Add(ev.Value);
        while(history.Count>6)history.RemoveAt(0);
        if(history.Count>0)ui.Plate(33,153,95,history.Count*78+21,Ink,cut:25,lip:5);
        for(int i=0;i<history.Count;i++) {
            var id=history[history.Count-i-1];var box=ui.Hit(48,170+78*i,64,64);
            ui.Plate(0,0,64,64,Ink,box,10,4,true,Accent(cards[id].Faction),$"Art/{id}");ui.Hover(box,cards[id]);
        }
        if(keep && !mine.Kept)Mulligan(v);
        else {
            DrawHand(v);
            if(keep)ui.Notify("等待对手确认起手");
            if(v.Phase is "option" or "discover")Choice(v);
            if(v.Phase=="target")ui.Notify(cards[v.Skill].Name+" · 选择目标");
        }
        previous=v;
        if(fresh && !skip) animation.PlayEvents(v,before,positions,targets,hand,Token);
        if(over) {
            var shade=ui.RectAt(0,0,1600,900,new Color("0e0c1cd6"));shade.MouseFilter=Control.MouseFilterEnum.Stop;shade.ZIndex=61;
            ui.Art(mine.Faction==1?"UI/sun":"UI/moon",688,110,224,224,shade);
            ui.Text(v.Winner==2?"平局":v.Winner==v.Side?"胜利":"落败",400,343,800,121,88,v.Winner==v.Side?Gold:Ivory,shade,face:ui.titleFont,outline:7);
            ui.Text($"{v.Turn} 回合     ·     {v.Version} 步",400,483,800,57,23,Dim,shade);
            ui.Btn("返回主界面",655,584,290,76,backToHome,true,25,shade,"arrow-left");
        }
    }
    void DrawSide(View v,int side){
        var p=v.Players[side];bool ours=side==v.Side;
        int y=ours?593:60;var color=Accent(p.Faction);
        var hero=ui.Hit(724,y,152,142);targets[side+1]=hero;hero.ButtonDown+=()=>input.Entity(side+1,hero,v);
        ui.Shadow(0,0,152,142,hero,true);
        ui.Plate(0,0,152,142,Ink,hero,0,10,true,color,$"Art/{p.Faction}");
        ui.Stat("heart",p.Hp,131,118,55,hero);
        hero.TooltipText=$"{Factions[p.Faction]} · {Leaders[p.Faction]}";
        var power=cards[p.PowerId];
        var moves=ours?BattleChecks.Moves(v,Kind.Power):[];
        var skill=ui.Hit(906,y+24,95,95);ui.Hover(skill,power);
        ui.Shadow(0,0,95,95,skill,true,moves.Count>0?Jade:null,10);
        ui.Plate(0,0,95,95,Ink,skill,0,8,true,Gold,$"Art/{power.Id}",moves.Count>0);
        ui.Stat("energy",power.Cost,47,4,37,skill);
        if(moves.Count==0)skill.Modulate=new Color(.75f,.74f,.73f);
        else skill.ButtonDown+=()=>input.Select(moves,skill,power);
        if(p.Relic!=0) {
            var relic=ui.Hit(597,y+31,83,83);ui.Plate(0,0,83,83,Ink,relic,19,6,false,Gold,$"Art/{p.Relic}");ui.Hover(relic,cards[p.Relic]);
        }
        for(int i=0;i<p.SecretCount;++i) {
            var secret=ui.Hit(681-40*i,y+1,39,39);
            ui.Plate(0,0,39,39,Wine,secret,0,3,true,Gold);
            ui.Text("?",0,0,39,39,24,Gold,secret,face:ui.digits);
            if(ours)ui.Hover(secret,cards[p.Secrets[i]]);else secret.TooltipText="奥秘";
        }
        int energyY=ours?801:39,energyX=ours?1213:1139;
        ui.Plate(energyX,energyY,359,62,Ink,cut:16,lip:5);
        ui.Text($"{p.Mana}/{p.Crystals}",energyX+2,energyY,78,60,22,Ivory,face:ui.digits);
        for(int i=0;i<10;i++) {
            var tint=i<p.Mana?Colors.White:i<p.Crystals?new Color("727981"):new Color("303541");
            ui.Art("UI/energy",energyX+76+i*27,energyY+16,28,30,tint:tint);
        }
        int dy=ours?514:136;
        ui.Shadow(1450,dy,99,132);
        for(int n=3;n>=0;n--) ui.Art(CardBack(p.Faction),1450+n*2,dy+n*3,90,118);
        ui.Plate(1473,dy+85,60,46,Ink,cut:9,lip:4);ui.Text(p.DeckSize.ToString(),1473,dy+83,60,46,24,Gold,face:ui.digits);
        for(int i=0;i<p.Board.Count;i++) {
            var u=p.Board[i];var card=cards[u.Card];
            var unit=ui.Hit(735+157*(i-(p.Board.Count-1)/2f),ours?417:223,130,154);
            unit.ButtonDown+=()=>input.Entity(u.Id,unit,v);targets[u.Id]=unit;
            var active=BattleChecks.Highlight(v,u.Id);
            Token(u,unit,active);ui.Hover(unit,card with{Attack=u.Attack,Health=u.Hp});
        }
    }
    void Token(Unit u,Control parent,bool active){
        if(u.Location) {
            ui.Shadow(1,8,128,138,parent,glow:active?Jade:null,blur:12);
            ui.Plate(1,8,128,138,Ink,parent,8,6,false,active?Jade:Brass,$"Art/{u.Card}",active);
            ui.Plate(3,108,124,36,Ink,parent,6,3,false,Brass);
            ui.Text(u.Ready?"就绪":$"冷却 {u.Cooldown}",7,109,75,34,17,u.Ready?Jade:Ivory,parent,face:ui.bold);
            ui.Text(u.Hp.ToString(),85,106,36,40,23,Gold,parent,face:ui.digits);
            return;
        }
        var card=cards[u.Card];bool guarded=(u.Flags&1)!=0;
        ui.Shadow(0,0,130,150,parent,true,active?new Color("7cff5c"):null,active?18:10);
        if(guarded)ui.Plate(-4,-4,138,159,Naval,parent,34,7,false,new Color("e4ecf2"));
        ui.Plate(0,0,130,150,Ink,parent,0,8,true,active?Jade:Accent(card.Faction),$"Art/{u.Card}",active);
        ui.Stat("attack",u.Attack,19,132,48,parent);ui.Stat("heart",u.Hp,112,132,48,parent,u.Hp<u.MaxHp);
        string[] flags=["shield","shield-check","eye-off","snowflake","ban"];
        string[] names=["守卫","护盾","隐匿","冻结","沉默"];
        var indexes=Enumerable.Range(0,5).Where(i=>(u.Flags&(1<<i))!=0).ToArray();
        parent.TooltipText=string.Join(" · ",indexes.Select(i=>names[i]));
        for(int i=0;i<indexes.Length;i++){
            float x=65+(i-(indexes.Length-1)*.5f)*30;
            ui.Plate(x-17,-8,34,34,Ink,parent,0,3,true,Gold);
            ui.Icon(flags[indexes[i]],x-11,-2,22,parent,indexes[i]==3?Aqua:Gold);
        }
    }
    void DrawHand(View v) {
        var p=v.Players[v.Side];int n=p.Hand.Count;
        float stride=Math.Min(146,585f/Math.Max(n-1,1));
        for(int i=0;i<n;i++) {
            var slot=i;var item=p.Hand[i];float offset=i-(n-1)*.5f;
            var card=cards[item.Card] with {Cost=item.Cost,Attack=item.Attack,Health=item.Health};
            var moves=BattleChecks.Moves(v,Kind.Play,slot);
            var b=ui.Hit(704+stride*offset,735+offset*offset*1.65f,159,224);
            hand.Add(i,b);b.RotationDegrees=offset*3.2f;
            ui.Face(card,0,0,159,b,playable:moves.Count>0);ui.Hover(b,card,true);
            if(moves.Count>0)b.ButtonDown+=()=>input.Select(moves,b,card);
            else b.Modulate=new Color(.86f,.86f,.88f);
        }
    }
}
