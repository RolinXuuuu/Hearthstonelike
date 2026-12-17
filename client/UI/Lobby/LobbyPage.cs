using static Ember.Presentation.Palette;
using Ember.Wire;
using Godot;

namespace Ember.UI;

internal sealed class LobbyPage(UiCanvas ui,UiPages pages,UiDialogs dialogs, Action<Op,string> Join, Action Back)
{
    public void RoomOptions(){
        var pane=dialogs.Dialog("好友对战",586,355);
        ui.Btn("创建房间",72,106,442,72,()=>{dialogs.CloseModal();Join(Op.Create,"");},true,25,pane,"plus");
        var id=ui.Field("","六位房间码",72,218,244,62,6,pane);
        void Enter(){var room=id.Text.Trim();dialogs.CloseModal();Join(Op.Join,room);}
        id.TextSubmitted+=_=>Enter();ui.Btn("加入房间",330,215,184,68,Enter,false,22,pane,"log-in");id.GrabFocus();
    }
    public void Waiting(string code){
        pages.Screen("waiting");ui.Text("房间码",400,214,800,66,43,Gold,face:ui.Fonts.Title,outline:6);
        ui.Text(code,400,280,800,158,108,Ivory,face:ui.Fonts.Digits,outline:11);
        pages.Note=ui.Text("等待对手加入",400,443,800,55,24,Dim,face:ui.Fonts.Bold,outline:4);
        ui.Btn("复制房间码",537,556,255,73,()=>{DisplayServer.ClipboardSet(code);pages.Notify("房间码已复制");},true,23,icon:"copy");
        ui.Btn("离开房间",808,556,255,73,Back,false,23,icon:"arrow-left");
    }
}
