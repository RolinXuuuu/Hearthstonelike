using static Ember.Presentation.Palette;
using Ember.Model;
using Godot;
using V=Godot.Vector2;

namespace Ember.UI;

// One gesture controller per page. The press belongs to a specific copy, not to a grid position.
internal sealed partial class DeckDrag : Node
{
    static readonly Rect2 Ledger=new(1137,166,445,615),Folio=new(29,166,1062,604);
    UiCanvas ui=null!;
    UiPages pages=null!;
    UiDialogs dialogs=null!;
    CardRenderer prints=null!;
    CardInspector inspector=null!;
    Button? origin;
    V start;
    Card card=null!;
    bool removing;
    Action? commit;
    string? error;
    Control? ghost,zone;
    Node3D engraving=null!;
    Label hint=null!;
    Rect2 target;

    public static DeckDrag Attach(UiCanvas ui,UiPages pages,UiDialogs dialogs,CardRenderer prints,CardInspector inspector,Control parent) {
        var drag=new DeckDrag{ui=ui,pages=pages,dialogs=dialogs,prints=prints,inspector=inspector,Name="DeckDrag"};
        parent.AddChild(drag);
        drag.GetWindow().FocusExited+=drag.Cancel;
        drag.SetProcessInput(false);
        return drag;
    }
    public override void _ExitTree() {
        GetWindow().FocusExited-=Cancel;
        if(origin!=null)Cancel();
    }
    public void Bind(Button button,Card item,bool remove,Func<string?> check,Action apply) {
        button.GuiInput+=input=>{
            if(input is not InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:true} down || dialogs.ModalOpen)return;
            Cancel();
            origin=button;start=button.GetGlobalTransform()*down.Position;
            card=item;removing=remove;commit=apply;error=check();target=remove?Folio:Ledger;
            SetProcessInput(true);
        };
    }
    void Lift() {
        inspector.HidePreview();pages.Selecting=true;ui.Sound("tab_in",-18);
        origin!.Modulate=new Color(.55f,.53f,.5f);
        Color tint=error!=null?Coral:removing?Gold:Jade;
        zone=ui.Group(target.Position.X,target.Position.Y,target.Size.X,target.Size.Y);
        zone.Name="DropZone";zone.ZIndex=39;
        var border=ui.Put(new Panel{MouseFilter=Control.MouseFilterEnum.Ignore},0,0,target.Size.X,target.Size.Y,zone);
        var style=new StyleBoxFlat{BgColor=new Color(tint,.09f),BorderColor=tint,ShadowColor=new Color(tint,.4f),ShadowSize=12};
        style.SetBorderWidthAll(3);style.SetCornerRadiusAll(8);border.AddThemeStyleboxOverride("panel",style);
        ghost=ui.Group(0,0,219,288);ghost.ZIndex=49;ghost.Name="LiftedCard";
        ui.Shadow(27,30,170,238,ghost,glow:tint,blur:16);
        engraving=prints.Emboss(ghost,card,card.Faction,true).model;
        ui.Plate(-38,278,295,42,Ink,ghost,9,3,false,tint);
        hint=ui.Text(error??(removing?"移出套牌":"加入套牌"),-36,278,291,42,19,tint,ghost,face:ui.Fonts.Bold,outline:2);
    }
    void Move(V point) {
        if(ghost==null)Lift();
        bool inside=target.HasPoint(point);
        zone!.Modulate=new Color(1,1,1,inside?1:.52f);
        ghost!.Position=(point-new V(110,132)).Clamp(new V(40,6),new V(1341,575));
        float tilt=Math.Clamp((point.X-start.X)/440,-1,1);
        engraving.Rotation=new(.16f,-tilt*.34f,tilt*.065f);
        if(error==null)hint.Text=inside?(removing?"移出 1 张":"加入 1 张"):(removing?"移出套牌":"加入套牌");
    }
    public void Cancel() {
        if(origin==null)return;
        SetProcessInput(false);
        if(IsInstanceValid(origin))origin.Modulate=Colors.White;
        if(ghost!=null) {
            ghost.Hide();ghost.QueueFree();zone!.Hide();zone.QueueFree();ghost=zone=null;
            pages.Selecting=false;
        }
        origin=null;commit=null;
    }
    public override void _Input(InputEvent e) {
        if(origin==null)return;
        if(dialogs.ModalOpen || !origin.IsVisibleInTree()){Cancel();return;}
        if(e is InputEventKey{Keycode:Key.Escape,Pressed:true} or InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true}) {
            Cancel();GetViewport().SetInputAsHandled();return;
        }
        if(e is not InputEventMouse mouse)return;
        V point=ui.Stage.GetGlobalTransformWithCanvas().AffineInverse()*mouse.Position;
        bool moved=point.DistanceSquaredTo(start)>=81;
        if(e is InputEventMouseMotion motion) {
            if((motion.ButtonMask&MouseButtonMask.Left)==0){Cancel();return;}
            if(ghost!=null || moved)Move(point);
        } else if(e is InputEventMouseButton{ButtonIndex:MouseButton.Left,Pressed:false}) {
            bool accept=ghost==null && !moved?origin.GetGlobalRect().HasPoint(point):target.HasPoint(point);
            var action=commit;
            Cancel();
            if(accept)action?.Invoke();
        }
    }
}
