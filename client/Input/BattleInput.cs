using Ember.Model;
using Ember.Precheck;
using Ember.Presentation;
using Ember.Wire;
using Godot;
using static Godot.GodotObject;
using Cmd=Ember.Wire.Command;
using V=Godot.Vector2;
using View=Ember.Wire.View;

namespace Ember.Controls;

internal interface ISelectionSurface : IBattleSurface
{
    bool Selecting {get;set;}
    void HidePreview();
}

internal sealed class BattleInput(ISelectionSurface ui, Dictionary<int,Button> targets,
                                  Func<bool> ready, Action<Cmd> submit,BattleStage3D stage)
{
    List<Cmd>? focus;
    bool dragging;
    V origin;
    AimCue? aim;
    Control? ghost,selectedSource;
    Card? ghostCard;
    PlacementGuide? placement;
    bool carrying,pinned;
    static readonly Rect2 PlayArea=new(188,173,1172,541);

    public void Submit(Cmd cmd) {
        if(!ready()) return;
        if(placement!=null && cmd.Kind==Kind.Play && placement.Instance==cmd.Instance) {
            placement.Close(true);placement=null;
        }
        ClearFocus();ui.HidePreview();submit(cmd);
    }
    public void ClearFocus() {
        if(focus?[0] is {Kind:Kind.Attack} attack)stage.Get(attack.Source)?.Brace(false,V.Zero);
        placement?.Close(false);placement=null;carrying=pinned=false;
        focus=null;ui.Selecting=false;dragging=false;ghostCard=null;
        if(IsInstanceValid(aim))aim!.QueueFree();aim=null;
        if(IsInstanceValid(ghost))ghost!.QueueFree();ghost=null;
        foreach(var b in targets.Values)if(IsInstanceValid(b))b.Modulate=Colors.White;
        if(IsInstanceValid(selectedSource))selectedSource!.Modulate=Colors.White;
        selectedSource=null;
    }
    public void Select(List<Cmd> moves,Control source,Card? card=null,IEnumerable<Unit>? row=null,int instance=0) {
        if(moves.Count==0 || !ready())return;
        ClearFocus();ui.HidePreview();focus=moves;ui.Selecting=true;ghostCard=card;
        if(moves[0].Kind==Kind.Attack)stage.Get(moves[0].Source)?.Brace(true,V.Zero);
        ui.Sound("tab_in",-16);
        selectedSource=source;source.Modulate=new Color(1.27f,1.23f,1.08f);
        if(card is { Kind:"unit" or "location" } && row!=null) {
            placement=new PlacementGuide(ui,stage,(id,x)=>{
                if(targets.TryGetValue(id,out var bar) && IsInstanceValid(bar))bar.Position=new(x-65,bar.Position.Y);
            },row.Select(u=>u.Id),card,instance);
            source.Modulate=new Color(.6f,.6f,.6f,.48f);
        } else if(moves[0].Target!=0)Highlight(moves);
    }
    void Highlight(List<Cmd> moves) {
        foreach(var (id,b) in targets)
            b.Modulate=moves.Any(c=>c.Target==id)?new Color(1.32f,1.45f,1.17f):new Color(.52f,.47f,.46f);
    }
    void Aim(V from,V here) {
        if(aim==null) {aim=new AimCue{ZIndex=42};ui.Stage.AddChild(aim);}
        aim.Point(from,here,HitAt(here) is {} c?targets[c.Target].GetGlobalRect():null);
    }
    void Place(InputEventMouse mouse,V here,PlacementGuide guide) {
        if(mouse is InputEventMouseMotion) {
            if(pinned)Aim(guide.Center,here);
            else if(carrying || dragging || (here-origin).Length()>11) {
                dragging=true;guide.Track(here);
            }
            return;
        }
        if(mouse is not InputEventMouseButton{ButtonIndex:MouseButton.Left} button)return;
        if(button.Pressed) {
            // A second click is owned by the lifted card, not by the unit moving under it.
            ui.Stage.GetViewport().SetInputAsHandled();
            if(pinned) {
                if(HitAt(here) is {} cmd)Submit(cmd);else ClearFocus();
                return;
            }
        } else {
            if(pinned || carrying)return;
            if(!dragging){carrying=true;guide.Track(here);return;}
        }
        guide.Track(here);
        if(guide.Slot<0){ClearFocus();return;}
        var allowed=BattleChecks.AtPosition(focus!,guide.Instance,guide.Slot);
        if(allowed.Count==0){ClearFocus();return;}
        if(allowed[0].Target==0){Submit(allowed[0]);return;}
        pinned=true;focus=allowed;Highlight(allowed);
        ui.Sound("select",-17);
    }
    public void Entity(int id,Button b,View v){
        if(v.Phase==ViewPhase.Target) {
            if(BattleChecks.Target(v.Legal,id) is {} choose)Submit(choose);
        } else if(focus!=null && BattleChecks.Target(focus,id) is {} hit) Submit(hit);
        else Select(BattleChecks.Moves(v,BattleChecks.Moves(v,Kind.Activate,id).Count>0?Kind.Activate:Kind.Attack,id),b);
    }
    public void Handle(InputEventMouse mouse,V here) {
        if(mouse is InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:true})origin=here;
        if(focus==null)return;
        if(mouse is InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true}) {ClearFocus();return;}
        if(placement!=null){Place(mouse,here,placement);return;}
        if(mouse is InputEventMouseMotion && focus[0].Kind==Kind.Attack)
            stage.Get(focus[0].Source)?.Brace(true,here-stage.At(focus[0].Source));
        if(mouse is InputEventMouseMotion motion && (motion.ButtonMask&MouseButtonMask.Left)!=0 && (here-origin).Length()>11) {
            dragging=true;
            if(focus[0].Target==0 && ghostCard!=null) {
                if(ghost==null) {ghost=ui.Face(ghostCard,0,0,168,ui.Stage);ghost.ZIndex=42;}
                ghost.Position=here-new V(84,118);ghost.Modulate=new Color(1,1,1,PlayArea.HasPoint(here)?.96f:.54f);
            } else Aim(origin,here);
        }
        if(mouse is not InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:false})return;
        if(focus[0].Target==0) {if(!dragging || PlayArea.HasPoint(here))Submit(focus[0]);else ClearFocus();return;}
        if(dragging) {if(HitAt(here) is {} c) Submit(c);else ClearFocus();}
    }
    Cmd? HitAt(V point)=>focus?.FirstOrDefault(c=>targets.TryGetValue(c.Target,out var b) && b.GetGlobalRect().HasPoint(point));
}
