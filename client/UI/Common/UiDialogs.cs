using static Ember.Presentation.Palette;
using static Godot.GodotObject;
using Godot;
using V=Godot.Vector2;

namespace Ember.UI;

internal sealed class UiDialogs(UiCanvas ui)
{
    Control? modal;
    public event Action? Opening;
    public bool ModalOpen=>IsInstanceValid(modal) && !modal!.IsQueuedForDeletion();

    public Control Open(Color backdrop) {
        Opening?.Invoke();
        CloseModal();
        modal=ui.RectAt(0,0,1600,900,backdrop);
        modal.MouseFilter=Control.MouseFilterEnum.Stop;
        modal.ZIndex=65;
        return modal;
    }
    public bool Owns(Control? layer)=>layer!=null && ReferenceEquals(layer,modal) && ModalOpen;
    public bool Close(Control layer) {
        if(!Owns(layer))return false;
        CloseModal();
        return true;
    }
    public void CloseModal() {
        var old=modal;
        modal=null;
        if(IsInstanceValid(old)) {old!.Hide();old.QueueFree();}
    }

    public Control Dialog(string title,float width,float height) {
        var modal=Open(new Color("100918b8"));
        var frame=ui.Group(800-width/2,450-height/2,width,height,modal);
        ui.Shadow(0,0,width,height,frame);ui.Prop("Panel",0,0,width,height,frame);
        if(height>=700)ui.Plate(width/2-183,20,366,70,Ink,frame,20,4,false,Brass);
        ui.Text(title,50,27,width-100,54,37,Gold,frame,face:ui.Fonts.Title,outline:3);
        ui.Tool("x","关闭",width-57,12,45,()=>Close(modal),frame);
        frame.CreateTween().TweenProperty(frame,"scale",V.One,.2).From(V.One*.87f).SetTrans(Tween.TransitionType.Back).SetEase(Tween.EaseType.Out);
        ui.Sound("modalwindow_swoosh_enter");return frame;
    }
    public void Confirm(string title,string label,Action confirm) {
        var frame=Dialog(title,536,213);
        var current=modal!;
        ui.Btn("取消",60,109,193,63,()=>Close(current),parent:frame);
        ui.Btn(label,281,109,193,63,()=>{if(Close(current))confirm();},true,parent:frame);
    }
}
