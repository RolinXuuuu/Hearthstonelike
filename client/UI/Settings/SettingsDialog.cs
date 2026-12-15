using Godot;
using static Ember.UI.UiSkin;

namespace Ember.UI;

internal sealed class SettingsDialog(UiSkin ui,string endpoint)
{
    public string Endpoint {get; private set;}=endpoint;
    public void Show(){
        var pane=ui.Dialog("设置",640,328);
        ui.Text("独立服",54,108,104,58,20,Dim,pane);
        var url=ui.Field(Endpoint,"ws://127.0.0.1:9071",164,108,414,58,180,pane);
        ui.Tool(ui.Muted?"volume-x":"volume-2",ui.Muted?"开启音效":"静音",65,207,63,()=>{Endpoint=url.Text.Trim();ui.Muted=!ui.Muted;Show();},pane);
        bool full=DisplayServer.WindowGetMode()==DisplayServer.WindowMode.Fullscreen;
        ui.Tool(full?"minimize":"maximize",full?"窗口模式":"全屏",144,207,63,()=>{Endpoint=url.Text.Trim();DisplayServer.WindowSetMode(full?DisplayServer.WindowMode.Windowed:DisplayServer.WindowMode.Fullscreen);Show();},pane);
        ui.Btn("保存",329,205,248,71,()=>{Endpoint=url.Text.Trim();ui.CloseModal();},true,24,pane,"check");
    }
}
