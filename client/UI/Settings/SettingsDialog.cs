using Godot;
using static Ember.UI.UiSkin;

namespace Ember.UI;

internal sealed class SettingsDialog(UiSkin ui,string endpoint,string player,Func<bool> signedIn)
{
    public string Endpoint {get; private set;}=endpoint;
    public string Player {get; private set;}=player;
    public void Show(){
        var pane=ui.Dialog("设置",640,418);
        ui.Text("独立服",54,108,104,58,20,Dim,pane);
        var url=ui.Field(Endpoint,"ws://127.0.0.1:9071",164,108,414,58,180,pane);
        ui.Text("数据服",54,188,104,58,20,Dim,pane);
        var data=ui.Field(Player,"http://127.0.0.1:9073",164,188,414,58,180,pane);
        data.Editable=!signedIn();data.ClearButtonEnabled=data.Editable;
        if(!data.Editable)data.TooltipText="退出账号后可修改";
        void Save(){Endpoint=url.Text.Trim();if(data.Editable)Player=data.Text.Trim();}
        ui.Tool(ui.Muted?"volume-x":"volume-2",ui.Muted?"开启音效":"静音",65,297,63,()=>{Save();ui.Muted=!ui.Muted;Show();},pane);
        bool full=DisplayServer.WindowGetMode()==DisplayServer.WindowMode.Fullscreen;
        ui.Tool(full?"minimize":"maximize",full?"窗口模式":"全屏",144,297,63,()=>{Save();DisplayServer.WindowSetMode(full?DisplayServer.WindowMode.Windowed:DisplayServer.WindowMode.Fullscreen);Show();},pane);
        ui.Btn("保存",329,295,248,71,()=>{Save();ui.CloseModal();},true,24,pane,"check");
    }
}
