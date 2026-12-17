using Ember.Wire;
using Godot;
using View=Ember.Wire.View;
using V=Godot.Vector2;

namespace Ember.Presentation;

internal enum Contact { Rest, Hover, Pressed }

internal sealed class BattleStage3D(IBattleSurface ui)
{
    readonly Dictionary<int,BattlePiece> actors=[];
    readonly Dictionary<int,PowerSeal> seals=[];
    TurnClock? clock;
    WindingKey winding=null!;
    readonly Dictionary<int,ManaRail> mana=[];
    public void TimeLeft(double seconds)=>clock?.TimeLeft(seconds);
    public TurnClock Clock=>clock!;
    public PowerSeal Seal(int side)=>seals[side];
    public WindingKey Winding=>winding;
    public void ClearCasts() {foreach(var seal in seals.Values)seal.ClearCast();}
    public int? PowerUsed(View last,View next,bool simple=false) {
        if(next.Version!=last.Version+1 || last.Side!=next.Side || last.Actor is not (0 or 1))return null;
        int side=last.Actor;
        var before=last.Players[side];var after=next.Players[side];
        if(before.PowerUsed || !after.PowerUsed || before.PowerId!=after.PowerId || before.Faction!=after.Faction)return null;
        if(!seals.TryGetValue(side,out var seal) || seal.Faction!=after.Faction)return null;
        Get(side+1)?.Play("Cast");
        seal.Ignite(ui,simple);
        return side;
    }
    public SubViewport World {get;private set;}=null!;
    static Vector3 Point(V p,float z)=>new((p.X-800)*.01f,(450-p.Y)*.01f,z);
    public static V Pixel(Vector3 p)=>new(800+p.X*100,450-p.Y*100);
    readonly Dictionary<int,V> anchors=[];
    readonly Dictionary<int,V> lastPosition=[];
    public static V UnitCenter(bool ours,int slot,int count)=>new(Precheck.BattleChecks.SlotX(slot,count),ours?494:300);
    public static V Leader(bool ours)=>new(800,ours?664:131);
    public IEnumerable<int> Entities=>actors.Keys;
    public BattlePiece? Get(int id)=>actors.GetValueOrDefault(id);
    public V At(int id)=>anchors.GetValueOrDefault(id,lastPosition.GetValueOrDefault(id,new(800,399)));
    public V Socket(int id,string name)=>Get(id) is {} a?Pixel(a.Socket(name)):At(id);
    public static Vector3 Feet(V center)=>Point(center,.43f);
    void Open() {
        var parent=ui.Stage.GetParent<Control>();
        if(!GodotObject.IsInstanceValid(World)||World.GetParent()!=parent) {
            Reset();
            World=new SubViewport{Name="MeridianView",OwnWorld3D=true,
                RenderTargetUpdateMode=SubViewport.UpdateMode.WhenVisible,GuiDisableInput=true};
            Studio.Quality(World,ui.Quality);
            parent.AddChild(World);
            World.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=9,
                Position=new(0,0,16),Near=.1f,Far=32,Current=true});
            Foundry.Light(World);
            var baseplate=Foundry.Mount(World,"Meridian",Foundry.Alloy(true));
            winding=new WindingKey(baseplate);
            foreach(Node3D clock in baseplate.FindChildren("Clock*","MeshInstance3D",true,false)) {
                if(clock.Name=="ClockWestSouth")continue;
                var to=clock.Position.X>0?Mathf.Tau:-Mathf.Tau;
                clock.CreateTween().SetLoops().TweenProperty(clock,"rotation:z",to,88).From(0f);
            }
        }
        // The render resolution varies with quality. Keep the board on the HUD's hit-test grid.
        var board=new TextureRect{ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            Texture=World.GetTexture(),MouseFilter=Control.MouseFilterEnum.Ignore};
        ui.Stage.AddChild(board);
        board.SetAnchorsAndOffsetsPreset(Control.LayoutPreset.FullRect);
    }
    public void Remove(int id) {
        if(!actors.Remove(id,out var a))return;
        lastPosition[id]=anchors[id];anchors.Remove(id);
        if(GodotObject.IsInstanceValid(a.Root)) {
            a.Root.Name=$"Retiring{a.Root.GetInstanceId()}";
            a.Root.Hide();a.Root.QueueFree();
        }
    }
    public void Reset() {
        clock?.Remove();clock=null;
        foreach(var rail in mana.Values)rail.Remove();
        mana.Clear();
        foreach(var seal in seals.Values)seal.Remove();
        seals.Clear();
        foreach(int id in actors.Keys.ToArray())Remove(id);
        lastPosition.Clear();
    }
    BattlePiece Place(int id,int card,V center,int flags) {
        var a=Get(id);
        if(a==null || a.Card!=card || a.NeedsFrame(flags)) {
            Remove(id);
            actors[id]=a=new BattlePiece(ui,World,card,flags,id<=2);
            if(id>2)a.Root.Name=$"Piece{card}_{id}";
        }
        anchors[id]=center;
        a.Root.Position=Feet(center);
        a.Root.Scale=Vector3.One;
        a.Root.RotationDegrees=new(-5f,Math.Clamp((800-center.X)*.021f,-10,10),0);
        a.Flags(flags);
        return a;
    }
    public BattlePiece Change(View v,int id,int card) {
        var final=v.Players.SelectMany(p=>p.Board).FirstOrDefault(u=>u.Id==id && u.Card==card);
        return Place(id,card,At(id),final?.Flags??0);
    }
    public BattlePiece Spawn(View v,int side,int id,int card,int source) {
        var board=v.Players[side].Board;
        var index=board.ToList().FindIndex(u=>u.Id==id);
        V slot=index<0?UnitCenter(v.Side==side,board.Count,board.Count+1):UnitCenter(v.Side==side,index,board.Count);
        if(source>2 && (lastPosition.ContainsKey(source)||!board.Any(u=>u.Id==source)))slot=At(source);
        return Place(id,card,slot,index<0?0:board[index].Flags);
    }
    public void Sync(View v,bool cancel=false) {
        Open();
        (clock??=new TurnClock(World)).Sync(v,cancel);
        if(cancel)foreach(var a in actors.Values)a.Reset();
        var live=new HashSet<int>{1,2};
        for(int side=0;side<2;side++) {
            var p=v.Players[side];
            if(!mana.TryGetValue(side,out var rack))mana[side]=rack=new ManaRail(World,v.Side==side);
            rack.Sync(p,cancel);
            bool enter=Get(side+1)==null && v.Version==0 && v.Phase==ViewPhase.Mulligan;
            var hero=Place(side+1,p.Faction,Leader(v.Side==side),p.Frozen?(int)UnitFlag.Frozen:0);
            if(enter)hero.Play("Spawn");
            bool fresh=!seals.TryGetValue(side,out var seal) || seal.Faction!=p.Faction;
            if(fresh) {
                seal?.Remove();seals[side]=seal=new PowerSeal(World,p.Faction,v.Side==side);
            }
            seal!.Sync(p.PowerUsed,side==v.Side && v.Legal.Any(c=>c.Kind==Wire.Kind.Power),cancel||fresh);
            for(int i=0;i<p.Board.Count;i++) {
                var u=p.Board[i];
                if(u.Location)continue;
                live.Add(u.Id);
                Place(u.Id,u.Card,UnitCenter(v.Side==side,i,p.Board.Count),u.Flags);
            }
        }
        foreach(var id in actors.Keys.Where(id=>!live.Contains(id)).ToArray())Remove(id);
        lastPosition.Clear();
    }
}
