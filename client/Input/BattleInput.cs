using Ember.Model;
using Ember.Precheck;
using Ember.UI;
using Ember.Wire;
using Godot;
using static Godot.GodotObject;
using Cmd=Ember.Wire.Command;
using V=Godot.Vector2;
using View=Ember.Wire.View;

namespace Ember.Controls;

internal sealed class BattleInput(UiSkin ui, Dictionary<int,Button> targets,
                                  Func<bool> ready, Action<Cmd> submit)
{
    List<Cmd>? focus;
    bool dragging;
    V origin;
    AimCue? aim;
    Control? ghost,selectedSource;
    Card? ghostCard;
    static readonly Rect2 PlayArea=new(188,173,1172,541);

    public void Submit(Cmd cmd) {
        if(!ready()) return;
        ClearFocus();ui.HidePreview();submit(cmd);
    }
    public void ClearFocus() {
        focus=null;ui.Selecting=false;dragging=false;ghostCard=null;
        if(IsInstanceValid(aim))aim!.QueueFree();aim=null;
        if(IsInstanceValid(ghost))ghost!.QueueFree();ghost=null;
        foreach(var b in targets.Values)if(IsInstanceValid(b))b.Modulate=Colors.White;
        if(IsInstanceValid(selectedSource))selectedSource!.Modulate=Colors.White;
        selectedSource=null;
    }
    public void Select(List<Cmd> moves,Control source,Card? card=null) {
        if(moves.Count==0 || !ready())return;
        ClearFocus();ui.HidePreview();focus=moves;ui.Selecting=true;ghostCard=card;
        ui.Sound("tab_in",-16);
        if(moves[0].Target!=0)foreach(var (id,b) in targets)
            b.Modulate=moves.Any(c=>c.Target==id)?new Color(1.32f,1.45f,1.17f):new Color(.52f,.47f,.46f);
        selectedSource=source;source.Modulate=new Color(1.27f,1.23f,1.08f);
    }
    public void Entity(int id,Button b,View v){
        if(v.Phase=="target") {
            if(BattleChecks.Target(v.Legal,id) is {} choose)Submit(choose);
        } else if(focus!=null && BattleChecks.Target(focus,id) is {} hit) Submit(hit);
        else Select(BattleChecks.Moves(v,BattleChecks.Moves(v,Kind.Activate,id).Count>0?Kind.Activate:Kind.Attack,id),b);
    }
    public void Handle(InputEventMouse mouse,V here) {
        if(mouse is InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:true})origin=here;
        if(focus==null)return;
        if(mouse is InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true}) {ClearFocus();return;}
        if(mouse is InputEventMouseMotion motion && (motion.ButtonMask&MouseButtonMask.Left)!=0 && (here-origin).Length()>11) {
            dragging=true;
            if(focus[0].Target==0 && ghostCard!=null) {
                if(ghost==null) {ghost=ui.Face(ghostCard,0,0,168,ui.Stage);ghost.ZIndex=42;}
                ghost.Position=here-new V(84,118);ghost.Modulate=new Color(1,1,1,PlayArea.HasPoint(here)?.96f:.54f);
            } else {
                if(aim==null) {aim=new AimCue{ZIndex=42};ui.Stage.AddChild(aim);}
                aim.Point(origin,here,HitAt(here) is {} c?targets[c.Target].GetGlobalRect():null);
            }
        }
        if(mouse is not InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:false})return;
        if(focus[0].Target==0) {if(!dragging || PlayArea.HasPoint(here))Submit(focus[0]);else ClearFocus();return;}
        if(dragging) {if(HitAt(here) is {} c) Submit(c);else ClearFocus();}
    }
    Cmd? HitAt(V point)=>focus?.FirstOrDefault(c=>targets.TryGetValue(c.Target,out var b) && b.GetGlobalRect().HasPoint(point));
}
