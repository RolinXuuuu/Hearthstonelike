using Ember.Model;
using Godot;
using static Godot.GodotObject;

namespace Ember.UI;

// Both hover and right-click inspection are scoped to the active page.
internal sealed class CardInspector(UiCanvas ui,CardRenderer prints,UiPages pages,UiDialogs dialogs)
{
    CardInspection? preview;
    Control? previewOwner;
    Control? room;

    bool CanInspect(Control item)=>!pages.Selecting && !dialogs.ModalOpen &&
        item.IsVisibleInTree() && pages.Stage.IsAncestorOf(item);

    public void BindInspection(Control item,Func<Card> resolve,Action? dismiss=null) {
        item.GuiInput+=e=>{
            if(e is not InputEventMouseButton{ButtonIndex:MouseButton.Right,Pressed:true} || !CanInspect(item))return;
            item.AcceptEvent();dismiss?.Invoke();Examine(resolve());
        };
    }
    public void CloseInspection() {
        if(room!=null)dialogs.Close(room);
        room=null;
    }
    public void Examine(Card card) {
        if(dialogs.ModalOpen || pages.Selecting || !pages.Stage.IsVisibleInTree() || pages.Cards.Find(card.Id)==null)return;
        var layer=dialogs.Open(new Color("080911d8"));
        room=layer;
        layer.Name="InspectionRoom";
        var viewer=ui.Put(new Orrery(),0,0,1600,900,layer);
        viewer.Open(ui,prints,card,pages.Cards,()=>dialogs.Close(layer));
        ui.Sound("modalwindow_swoosh_enter",-16);
    }

    public void Hover(Control item,Card card,bool inHand=false) {
        BindInspection(item,()=>card);
        item.MouseEntered+=()=>{
            if(!CanInspect(item))return;
            HidePreview();previewOwner=item;
            var p=item.GetGlobalRect();
            const float w=360,h=472;
            float x=inHand?p.GetCenter().X-w/2:p.End.X+4;
            if(x+w>1600)x=p.Position.X-w-4;
            float y=inHand?900-h:Math.Clamp(p.GetCenter().Y-h/2,0,900-h);
            preview=ui.Put(new CardInspection(),Math.Clamp(x,0,1600-w),y,w,h);
            preview.Build(ui,prints,card,inHand);
            ui.Sound("in_game_hover",-20);
        };
        item.GuiInput+=e=>{
            if(previewOwner==item && preview!=null && e is InputEventMouseMotion motion)
                preview.Track(motion.Position/item.Size);
        };
        item.MouseExited+=()=>{if(previewOwner==item)HidePreview();};
    }
    public void HidePreview() {
        ui.Table.ClosePreview();
        if(IsInstanceValid(preview)) {preview!.Hide(); preview.QueueFree();}
        previewOwner=null;
        preview=null;
    }
}
