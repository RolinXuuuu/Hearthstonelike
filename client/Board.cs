using Ember.Model;
using Ember.Wire;
using Godot;
using Cmd=Ember.Wire.Command;
using V=Godot.Vector2;
using View=Ember.Wire.View;

namespace Ember;

public partial class Main
{
    readonly Dictionary<int,Button> targets=[];
    readonly Dictionary<int,Control> hand=[];
    readonly List<int> history=[];
    View? previous;
    List<Cmd>? focus;
    int mulligan;
    bool dragging;
    V origin;
    AimCue? aim;
    Control? ghost;
    Control? selectedSource;
    int ghostCard;
    static readonly Rect2 PlayArea=new(188,173,1172,541);
    static string CardBack(int faction)=>faction==2?"UI/frost_back":"UI/back";
    void Submit(Cmd cmd) {
        if(timeline.Waiting || net.Busy || timeline.Shown?.Version!=net.Latest?.Version)return;
        ClearFocus();HidePreview();net.Submit(cmd);
    }
    void ClearFocus() {
        focus=null;dragging=false;ghostCard=0;
        if(IsInstanceValid(aim))aim!.QueueFree();aim=null;
        if(IsInstanceValid(ghost))ghost!.QueueFree();ghost=null;
        foreach(var b in targets.Values)if(IsInstanceValid(b))b.Modulate=Colors.White;
        if(IsInstanceValid(selectedSource))selectedSource!.Modulate=Colors.White;
        selectedSource=null;
    }
    void Select(List<Cmd> moves,Control source,int card=0) {
        if(moves.Count==0 || timeline.Waiting || net.Busy)return;
        ClearFocus();HidePreview();focus=moves;ghostCard=card;
        Sound("tab_in",-16);
        if(moves[0].Target!=0)foreach(var (id,b) in targets)
            b.Modulate=moves.Any(c=>c.Target==id)?new Color(1.32f,1.45f,1.17f):new Color(.52f,.47f,.46f);
        selectedSource=source;source.Modulate=new Color(1.27f,1.23f,1.08f);
    }
    void Entity(int id,Button b,View v){
        if(v.Phase=="target") {
            if(v.Legal.FirstOrDefault(c=>c.Target==id) is {} choose)Submit(choose);
        } else if(focus?.FirstOrDefault(c=>c.Target==id) is {} hit) Submit(hit);
        else Select(v.Legal.Where(c=>c.Kind==Kind.Attack && c.Source==id).ToList(),b);
    }
    public override void _Input(InputEvent e) {
        if(e is InputEventKey{Keycode:Key.Escape,Pressed:true,Echo:false}) {
            if(modal!=null)CloseModal();else if(focus!=null)ClearFocus();else if(page=="builder")Home();else if(page=="home")Settings();
            return;
        }
        if(page!="board" || modal!=null || e is not InputEventMouse mouse)return;
        V here=GetGlobalTransformWithCanvas().AffineInverse()*mouse.Position;
        if(e is InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:true})origin=here;
        if(focus==null)return;
        if(e is InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true}) {ClearFocus();return;}
        if(mouse is InputEventMouseMotion motion && (motion.ButtonMask&MouseButtonMask.Left)!=0 && (here-origin).Length()>11) {
            dragging=true;
            if(focus[0].Target==0 && ghostCard>0) {
                if(ghost==null) {ghost=Face(cards[ghostCard],0,0,168,stage);ghost.ZIndex=42;}
                ghost.Position=here-new V(84,118);ghost.Modulate=new Color(1,1,1,PlayArea.HasPoint(here)?.96f:.54f);
            } else {
                if(aim==null) {aim=new AimCue{ZIndex=42};stage.AddChild(aim);}
                aim.Point(origin,here,HitAt(here) is {} c?targets[c.Target].GetGlobalRect():null);
            }
        }
        if(e is not InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:false})return;
        if(focus[0].Target==0) {if(!dragging || PlayArea.HasPoint(here))Submit(focus[0]);else ClearFocus();return;}
        if(dragging) {if(HitAt(here) is {} c) Submit(c);else ClearFocus();}
    }
    Cmd? HitAt(V point)=>focus?.FirstOrDefault(c=>targets.TryGetValue(c.Target,out var b) && b.GetGlobalRect().HasPoint(point));

    void Board(View v) {
        var before=previous;
        var positions=targets.ToDictionary(pair=>pair.Key,pair=>pair.Value.Position);
        ClearFocus();targets.Clear();hand.Clear();Screen("board");
        var mine=v.Players[v.Side]; int other=1-v.Side;
        bool over=v.Phase=="over", myTurn=v.Actor==v.Side, keep=v.Phase=="mulligan";
        if(!keep)mulligan=0;
        var table=Art(mine.Faction==2?"World/frost":"World/sunstone",0,0,1600,900);
        var surface=new ShaderMaterial{Shader=GD.Load<Shader>("res://Art/table.gdshader")};
        surface.SetShaderParameter("frost",mine.Faction==2);table.Material=surface;
        for(int i=0;i<v.Players[other].HandCount;i++) {
            var gap=i-(v.Players[other].HandCount-1)*.5f;
            var back=Art(CardBack(v.Players[other].Faction),748+gap*62,-86-gap*gap*.93f,104,137);
            back.PivotOffset=new(52,68);back.RotationDegrees=-gap*5;
        }
        DrawSide(v,other);DrawSide(v,v.Side);
        Plate(14,16,212,78,Ink,lip:5);
        Text(training?"陪练对局":$"房间 {code}",20,21,198,34,21,Gold,face:bold);
        Text(keep?"起手阶段":$"第 {v.Turn} 回合",20,53,198,31,17,Dim);
        var concede=Tool("flag","认输",1524,21,55,()=>Confirm("确认认输？","认输",()=>Submit(new Cmd{Kind=Kind.Concede})));
        Disable(concede,over);
        if(v.Legal.Count==1 && v.Legal[0].Kind==Kind.End) Shadow(1361,359,214,78,glow:Jade,blur:15);
        var end=Btn(myTurn?"结束回合":"对手回合",1361,359,214,78,()=>Submit(new Cmd{Kind=Kind.End}),myTurn,24);
        Disable(end,!v.Legal.Any(c=>c.Kind==Kind.End));
        Plate(1410,290,116,58,Ink,cut:22,lip:4);Icon("hourglass",1425,306,26);
        clock=Text("",1450,287,65,60,27,face:digits,outline:3);
        note=Text(v.Players[other].Connected?"":"对手暂时离线",459,376,682,44,21,Gold,face:bold,outline:5);
        bool fresh=before==null||v.Version>before.Version;
        if(fresh)foreach(var ev in v.Events)if(ev.Type is "play" or "reveal")history.Add(ev.Value);
        while(history.Count>6)history.RemoveAt(0);
        if(history.Count>0)Plate(33,153,95,history.Count*78+21,Ink,cut:25,lip:5);
        for(int i=0;i<history.Count;i++) {
            var id=history[history.Count-i-1];var box=Hit(48,170+78*i,64,64);
            Plate(0,0,64,64,Ink,box,10,4,true,Accent(cards[id].Faction),$"Art/{id}");Hover(box,cards[id]);
        }
        if(keep && !mine.Kept)Mulligan(v);
        else {
            DrawHand(v);
            if(keep)Notify("等待对手确认起手");
            if(v.Phase is "option" or "discover")Choice(v);
            if(v.Phase=="target")Notify(cards[v.Skill].Name+" · 选择目标");
        }
        previous=v;
        if(fresh && !Input.IsKeyPressed(Key.Space) && !Args.Contains("--autoplay")) PlayEvents(v,before,positions);
        if(over) {
            var shade=RectAt(0,0,1600,900,new Color("0e0c1cd6"));shade.MouseFilter=MouseFilterEnum.Stop;shade.ZIndex=61;
            Art(mine.Faction==1?"UI/sun":"UI/moon",688,110,224,224,shade);
            Text(v.Winner==2?"平局":v.Winner==v.Side?"胜利":"落败",400,343,800,121,88,v.Winner==v.Side?Gold:Ivory,shade,face:titleFont,outline:7);
            Text($"{v.Turn} 回合     ·     {v.Version} 步",400,483,800,57,23,Dim,shade);
            Btn("返回主界面",655,584,290,76,Back,true,25,shade,"arrow-left");
        }
    }
    void DrawSide(View v,int side){
        var p=v.Players[side];bool ours=side==v.Side;
        int y=ours?593:60;var color=Accent(p.Faction);
        var hero=Hit(724,y,152,142);targets[side+1]=hero;hero.ButtonDown+=()=>Entity(side+1,hero,v);
        Shadow(0,0,152,142,hero,true);
        Plate(0,0,152,142,Ink,hero,0,10,true,color,$"Art/{p.Faction}");
        Stat("heart",p.Hp,131,118,55,hero);
        hero.TooltipText=$"{Factions[p.Faction]} · {Leaders[p.Faction]}";
        var power=cards[9100+p.Faction];
        var moves=ours?v.Legal.Where(c=>c.Kind==Kind.Power).ToList():[];
        var skill=Hit(906,y+24,95,95);Hover(skill,power);
        Shadow(0,0,95,95,skill,true,moves.Count>0?Jade:null,10);
        Plate(0,0,95,95,Ink,skill,0,8,true,Gold,$"Art/{power.Id}",moves.Count>0);
        Stat("energy",power.Cost,47,4,37,skill);
        if(moves.Count==0)skill.Modulate=new Color(.75f,.74f,.73f);
        else skill.ButtonDown+=()=>Select(moves,skill,power.Id);
        if(p.Relic!=0) {
            var relic=Hit(597,y+31,83,83);Plate(0,0,83,83,Ink,relic,19,6,false,Gold,$"Art/{p.Relic}");Hover(relic,cards[p.Relic]);
        }
        if(p.Concealed) {
            var secret=Hit(662,y+3,61,61);Plate(0,0,61,61,Wine,secret,0,4,true,Gold);
            Text("?",0,0,61,61,36,Gold,secret,face:digits);
            if(p.Secret!=0)Hover(secret,cards[p.Secret]);else secret.TooltipText="伏线";
        }
        int energyY=ours?801:39,energyX=ours?1213:1139;
        Plate(energyX,energyY,359,62,Ink,cut:16,lip:5);
        Text($"{p.Mana}/{p.Crystals}",energyX+2,energyY,78,60,22,Ivory,face:digits);
        for(int i=0;i<10;i++) {
            var tint=i<p.Mana?Colors.White:i<p.Crystals?new Color("727981"):new Color("303541");
            Art("UI/energy",energyX+76+i*27,energyY+16,28,30,tint:tint);
        }
        int dy=ours?514:136;
        Shadow(1450,dy,99,132);
        for(int n=3;n>=0;n--) Art(CardBack(p.Faction),1450+n*2,dy+n*3,90,118);
        Plate(1473,dy+85,60,46,Ink,cut:9,lip:4);Text(p.DeckSize.ToString(),1473,dy+83,60,46,24,Gold,face:digits);
        for(int i=0;i<p.Board.Count;i++) {
            var u=p.Board[i];var card=cards[u.Card];
            var unit=Hit(735+157*(i-(p.Board.Count-1)/2f),ours?417:223,130,154);
            unit.ButtonDown+=()=>Entity(u.Id,unit,v);targets[u.Id]=unit;
            var active=v.Legal.Any(c=>c.Kind==Kind.Attack&&c.Source==u.Id||c.Kind==Kind.Choose&&c.Target==u.Id);
            Token(u,unit,active);Hover(unit,card with{Attack=u.Attack,Health=u.Hp});
        }
    }
    void Token(Unit u,Control parent,bool active){
        var card=cards[u.Card];bool guarded=(u.Flags&1)!=0;
        Shadow(0,0,130,150,parent,true,active?new Color("7cff5c"):null,active?18:10);
        if(guarded)Plate(-4,-4,138,159,Naval,parent,34,7,false,new Color("e4ecf2"));
        Plate(0,0,130,150,Ink,parent,0,8,true,active?Jade:Accent(card.Faction),$"Art/{u.Card}",active);
        Stat("attack",u.Attack,19,132,48,parent);Stat("heart",u.Hp,112,132,48,parent,u.Hp<u.MaxHp);
        string[] flags=["shield","shield-check","eye-off","snowflake","ban"];
        string[] names=["守卫","护盾","隐匿","冻结","沉默"];
        var indexes=Enumerable.Range(0,5).Where(i=>(u.Flags&(1<<i))!=0).ToArray();
        parent.TooltipText=string.Join(" · ",indexes.Select(i=>names[i]));
        for(int i=0;i<indexes.Length;i++){
            float x=65+(i-(indexes.Length-1)*.5f)*30;
            Plate(x-17,-8,34,34,Ink,parent,0,3,true,Gold);
            Icon(flags[indexes[i]],x-11,-2,22,parent,indexes[i]==3?Aqua:Gold);
        }
    }
    void DrawHand(View v) {
        var p=v.Players[v.Side];int n=p.Hand.Count;
        float stride=Math.Min(146,585f/Math.Max(n-1,1));
        for(int i=0;i<n;i++) {
            var slot=i;var card=cards[p.Hand[i]];float offset=i-(n-1)*.5f;
            var moves=v.Legal.Where(c=>c.Kind==Kind.Play&&c.Source==slot).ToList();
            var b=Hit(704+stride*offset,735+offset*offset*1.65f,159,224);
            hand.Add(i,b);b.RotationDegrees=offset*3.2f;
            Face(card,0,0,159,b,playable:moves.Count>0);Hover(b,card,true);
            if(moves.Count>0)b.ButtonDown+=()=>Select(moves,b,card.Id);
            else b.Modulate=new Color(.86f,.86f,.88f);
        }
    }
}
