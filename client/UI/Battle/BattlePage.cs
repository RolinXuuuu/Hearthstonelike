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
    readonly CardMotion motion;
    readonly Action backToHome;
    readonly Action<View> repeatPractice;
    readonly Dictionary<int,Button> targets=[];
    readonly Dictionary<int,Control> hand=[];
    readonly ActionJournal history=new();
    readonly JournalRail journal=new();
    View? previous;
    View? playing;
    public bool Busy=>playing!=null;
    Label? clock;
    int mulligan;
    double countdown;
    bool training;
    string code="";

    public BattlePage(UiSkin ui,IReadOnlyDictionary<int,Card> defaults,Func<bool> ready,Action<Cmd> submit,Action back,Action<View> repeat) {
        this.ui=ui;
        cards=new BattleCards(defaults);
        animation=new BattleAnimation(ui);
        motion=new CardMotion(ui,cards);
        input=new BattleInput(ui,targets,ready,cmd=>{
            motion.Submitted=cmd.Kind==Kind.Play?cmd.Instance:0;
            submit(cmd);
        },animation.Stage);
        backToHome=back;repeatPractice=repeat;
    }
    public void Reset()=>Reset(false);
    void Reset(bool preserveActions) {
        motion.Clear();
        animation.Reset();playing=null;
        cards.Reset();
        input.ClearFocus();targets.Clear();hand.Clear();journal.Clear();
        if(!preserveActions){history.Clear();code="";training=false;countdown=0;}
        previous=null;clock=null;mulligan=0;
    }
    public void Accept(Reply reply) {
        if(reply.Error!="")motion.Clear();
        if(reply.Token!="")Reset(code!="" && reply.Room==code);
        cards.Accept(reply);
        if(reply.View!=null)history.Accept(reply.View);
        code=reply.Room;training=reply.Training;
        countdown=(reply.View?.RemainingMs??0)/1000.0;
    }
    public void Tick(double delta,bool skip,int queued) {
        if(animation.Tick(delta,skip,queued) && playing!=null) {
            var end=playing;playing=null;
            Render(end,skip);
        }
        countdown=Math.Max(0,countdown-delta);
        if(skip)animation.Stage.ClearCasts();
        if(GodotObject.IsInstanceValid(clock)) {
            animation.Stage.TimeLeft(countdown);
            clock!.Text=$"{(int)Math.Ceiling(countdown)}";
            clock.AddThemeColorOverride("font_color",countdown<=10?Coral:Ivory);
        }
    }
    public void CancelSelection(){if(previous?.Phase!="over")input.ClearFocus();}
    public void Handle(InputEventMouse mouse,Vector2 point)=>input.Handle(mouse,point);
    void Concede() {
        input.ClearFocus();
        ui.Confirm("确认认输？","认输",()=>input.Submit(new Cmd{Kind=Kind.Concede}));
    }

    public void Show(View v,bool skip) {
        ui.CloseInspection();
        if(skip)motion.Clear();
        else if(previous!=null && v.Version>previous.Version) {
            motion.Play(previous,v,hand);
            animation.Stage.PowerUsed(previous,v,ui.SimpleEffects);
        }
        input.ClearFocus();ui.HidePreview();
        if(playing!=null){animation.Cancel();playing=null;}
        if(!skip && previous!=null && v.Version>previous.Version && animation.Start(v,targets,hand)) {
            playing=v;
            return;
        }
        Render(v,skip);
    }
    void Render(View v,bool skip) {
        var before=previous;
        input.ClearFocus();targets.Clear();hand.Clear();ui.Screen("board");
        animation.Sync(v,skip);
        var mine=v.Players[v.Side]; int other=1-v.Side;
        bool over=v.Phase=="over", myTurn=v.Actor==v.Side, keep=v.Phase=="mulligan";
        if(!keep)mulligan=0;
        for(int i=0;i<v.Players[other].HandCount;i++) {
            var gap=i-(v.Players[other].HandCount-1)*.5f;
            var back=ui.Sleeve(v.Players[other].Faction,748+gap*62,-86-gap*gap*.93f,104,137);
            back.PivotOffset=new(52,68);back.RotationDegrees=-gap*5;
        }
        DrawSide(v,other);DrawSide(v,v.Side);
        ui.Text(code=="DEMO"?"战斗演示":training?"陪练对局":$"房间 {code}",20,21,198,34,21,Gold,face:ui.bold);
        ui.Text(keep?"起手阶段":$"第 {v.Turn} 回合",20,53,198,31,17,Dim);
        var concede=ui.Tool("flag","认输",1524,21,55,Concede);
        if(code=="DEMO")concede.Hide();
        Disable(concede,over);
        var end=ui.Hit(1369,365,198,66,()=>{ui.Sound("select");input.Submit(new Cmd{Kind=Kind.End});});
        end.Name="EndTurn";
        var caption=ui.Text(myTurn?"结束回合":"对手回合",0,0,198,66,24,myTurn?Ivory:Dim,end,face:ui.bold,outline:3);
        end.Disabled=!v.Legal.Any(c=>c.Kind==Kind.End);
        if(end.Disabled)end.MouseDefaultCursorShape=Control.CursorShape.Arrow;
        animation.Stage.BindClock(end,caption);
        clock=ui.Text("",1439,294,58,46,23,face:ui.digits,outline:3);
        clock.Name="TurnSeconds";
        ui.Note=ui.Text(v.Players[other].Connected?"":"对手暂时离线",459,376,682,44,21,Gold,face:ui.bold,outline:5);
        bool fresh=before==null||v.Version>before.Version;
        journal.Draw(ui,cards,animation.Stage.World,history.VisibleAt(v.Version),v.Side,skip);
        if(keep && !mine.Kept)Mulligan(v);
        else {
            DrawHand(v);
            if(keep)ui.Notify("等待对手确认起手");
            if(v.Phase is "option" or "discover")Choice(v);
            if(v.Phase=="target")ui.Notify(cards[v.Skill].Name+" · 选择目标");
        }
        previous=v;
        if(over)Result(v,skip || !fresh || before==null);
    }
    void DrawSide(View v,int side){
        var p=v.Players[side];bool ours=side==v.Side;
        int y=ours?593:60;
        var hero=ui.Hit(724,y,152,142);targets[side+1]=hero;hero.ButtonDown+=()=>input.Entity(side+1,hero,v);
        HeroHud(p,hero,y,BattleChecks.Highlight(v,side+1));
        if(p.HeroCard!=0)ui.Hover(hero,cards[p.HeroCard]);
        if(p.Immune)ui.Text("免疫",0,93,152,32,18,Gold,hero,face:ui.bold,outline:3);
        var power=cards[p.PowerId] with {Cost=p.PowerCost};
        var moves=ours?BattleChecks.Moves(v,Kind.Power):[];
        var skill=ui.Hit(908,y+15,112,112);ui.Hover(skill,power);
        animation.Stage.BindPower(side,skill);
        if(!p.PowerUsed)ui.Stat("energy",power.Cost,56,6,37,skill);
        if(moves.Count>0) {
            Ward(skill,0,true);
            skill.ButtonDown+=()=>input.Select(moves,skill,power);
        } else skill.MouseDefaultCursorShape=Control.CursorShape.Arrow;
        if(p.Relic!=0) {
            var relic=ui.Hit(597,y+31,83,83);
            if(p.Relic is 10020 or 10040 or 10058)ui.Prop($"Relic{p.Relic}",0,0,83,83,relic);
            else ui.Plate(0,0,83,83,Ink,relic,19,6,false,Gold,$"Art/{p.Relic}");
            ui.Hover(relic,cards[p.Relic]);
        }
        for(int i=0;i<p.SecretCount;++i) {
            var secret=ui.Hit(681-40*i,y-2,39,39);
            ui.Plate(0,0,39,39,Wine,secret,0,3,true,Gold);
            ui.Text("?",0,0,39,39,24,Gold,secret,face:ui.digits);
            if(ours)ui.Hover(secret,cards[p.Secrets[i]]);else secret.TooltipText="奥秘";
        }
        int energyY=ours?801:39,energyX=ours?1213:1139;
        int bonus=Math.Max(0,p.Mana-p.Crystals+p.Locked);
        ui.Text($"{p.Mana}/{p.Crystals}",energyX+5,energyY,76,60,20,bonus>0?Gold:Ivory,face:ui.digits,outline:3);
        if(p.Overload>0 || p.Locked>0 || bonus>0) {
            int top=ours?energyY-33:energyY+61;
            var states=new List<string>();
            if(p.Locked>0)states.Add($"已锁 {p.Locked}");
            if(p.Overload>0)states.Add($"下回合过载 {p.Overload}");
            if(bonus>0)states.Add($"临时 +{bonus}");
            ui.Text(string.Join("   ",states),energyX+5,top,340,31,17,states.Count==1 && bonus>0?Gold:Coral,face:ui.bold,outline:4);
        }
        int dy=ours?514:136;
        ui.Shadow(1450,dy,99,132);
        for(int n=3;n>=0;n--) ui.Sleeve(p.Faction,1450+n*2,dy+n*3,90,118);
        ui.Plate(1473,dy+85,60,46,Ink,cut:9,lip:4);ui.Text(p.DeckSize.ToString(),1473,dy+83,60,46,24,Gold,face:ui.digits);
        for(int i=0;i<p.Board.Count;i++) {
            var u=p.Board[i];var card=cards[u.Card];
            var center=BattleStage3D.UnitCenter(ours,i,p.Board.Count);
            var unit=ui.Hit(center.X-65,center.Y-77,130,154);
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
        if(active || (u.Flags&10)!=0)Ward(parent,u.Flags,active);
        ui.Shadow(12,127,106,14,parent,true,active?Jade:null,active?10:4);
        ui.Plate(7,124,116,17,Ink,parent,8,4,false,active?Jade:guarded?Ivory:Accent(card.Faction),lit:active);
        ui.Stat("attack",u.Attack,19,132,48,parent).Name="Power";
        ui.Stat("heart",u.Hp,112,132,48,parent,u.Hp<u.MaxHp).Name="Hp";
        StatusIcons(u.Flags,parent);
        if(u.Dormant>0)ui.Text($"休眠 {u.Dormant}",0,62,130,36,19,Gold,parent,face:ui.bold,outline:3);
    }
    void DrawHand(View v) {
        var p=v.Players[v.Side];int n=p.Hand.Count;
        for(int i=0;i<n;i++) {
            var slot=i;var item=p.Hand[i];
            var card=cards[item.Card] with {Cost=item.Cost,Attack=item.Attack,Health=item.Health};
            var moves=BattleChecks.Moves(v,Kind.Play,slot);
            var trade=BattleChecks.Moves(v,Kind.Trade,slot).SingleOrDefault();
            var (at,angle)=CardMotion.Fan(i,n);
            var b=ui.Hit(at.X,at.Y,159,224);
            hand.Add(i,b);b.RotationDegrees=angle;b.Name=$"Hand{item.Instance}";
            ui.Face(card,0,0,159,b,playable:moves.Count>0);ui.Hover(b,card,true);
            if(trade!=null) {
                var button=ui.Btn("交易 1",12,-37,91,36,()=>input.Submit(trade),true,17,b);
                button.Name=$"Trade{item.Instance}";
            }
            var state=item.LifeCost?"生命支付":item.Temporary?"临时":item.Inherited>0?$"法强 +{item.Inherited*2}":
                item.ExtraFlags switch {2=>"圣盾",512=>"吸血",32768=>"突袭",256=>"复生",128=>"风怒",_=>""};
            if(state!="")ui.Text(state,3,24,153,29,17,item.LifeCost?Coral:Gold,b,face:ui.bold,outline:3);
            if((i==0 || i==n-1) && card.Keywords.Contains("OUTCAST")) {
                ui.Plate(24,-29,76,32,Ink,b,9,3,false,Jade,lit:true);
                ui.Text("流放",24,-29,76,32,17,Jade,b,face:ui.bold,outline:2);
            }
            if(moves.Count>0)b.ButtonDown+=()=>input.Select(moves,b,card,p.Board,item.Instance);
            else b.Modulate=new Color(.86f,.86f,.88f);
        }
    }
}
