using static Ember.Presentation.Palette;
using Godot;

namespace Ember.UI;

internal sealed class SettingsDialog(UiCanvas ui,UiPages pages,UiDialogs dialogs,ViewPreferences prefs,string endpoint,string player,Func<bool> signedIn)
{
    public string Endpoint {get; private set;}=endpoint;
    public string Player {get; private set;}=player;
    const string DisplayFile="user://display.cfg";
    static bool Sync=>DisplayServer.WindowGetVsyncMode()!=DisplayServer.VSyncMode.Disabled;
    static void SetSync(bool on)=>DisplayServer.WindowSetVsyncMode(on?DisplayServer.VSyncMode.Enabled:DisplayServer.VSyncMode.Disabled);
    public void LoadDisplay() {
        using var cfg=new ConfigFile();
        if(cfg.Load(DisplayFile)!=Error.Ok)return;
        if(cfg.HasSectionKey("display","vsync"))SetSync(cfg.GetValue("display","vsync").AsBool());
        ui.Table.QualityLevel(cfg.GetValue("display","quality",1).AsInt32());
        prefs.ReduceShake=cfg.GetValue("display","reduce_shake",false).AsBool();
        prefs.SimpleEffects=cfg.GetValue("display","simple_fx",false).AsBool();
        prefs.Muted=cfg.GetValue("sound","muted",false).AsBool();
    }
    void SaveDisplay() {
        using var cfg=new ConfigFile();
        cfg.SetValue("display","vsync",Sync);
        cfg.SetValue("display","quality",ui.Table.Quality);
        cfg.SetValue("display","reduce_shake",prefs.ReduceShake);
        cfg.SetValue("display","simple_fx",prefs.SimpleEffects);
        cfg.SetValue("sound","muted",prefs.Muted);
        if(cfg.Save(DisplayFile)!=Error.Ok)pages.Notify("无法保存显示设置");
    }
    public void Show(){
        var pane=dialogs.Dialog("设置",640,560);
        ui.Text("独立服",54,108,104,58,20,Dim,pane);
        var url=ui.Field(Endpoint,"ws://127.0.0.1:9071",164,108,414,58,180,pane);
        ui.Text("数据服",54,188,104,58,20,Dim,pane);
        var data=ui.Field(Player,"http://127.0.0.1:9073",164,188,414,58,180,pane);
        data.Editable=!signedIn();data.ClearButtonEnabled=data.Editable;
        if(!data.Editable)data.TooltipText="退出账号后可修改";
        void Save(){Endpoint=url.Text.Trim();if(data.Editable)Player=data.Text.Trim();}
        ui.Text("画质",54,265,104,49,20,Dim,pane);
        string[] levels=["流畅","标准","精细"];
        for(int k=0;k<3;k++) {
            int level=k;
            ui.Btn(levels[k],164+142*k,265,130,49,()=>{Save();ui.Table.QualityLevel(level);SaveDisplay();Show();},ui.Table.Quality==k,20,pane);
        }
        var shake=ui.Put(new CheckBox{Text="减少震动",ButtonPressed=prefs.ReduceShake},106,343,146,45,pane);
        var simple=ui.Put(new CheckBox{Text="简化特效",ButtonPressed=prefs.SimpleEffects},260,343,146,45,pane);
        var sync=ui.Put(new CheckBox{Text="垂直同步",ButtonPressed=Sync},414,343,146,45,pane);
        foreach(var box in new[]{shake,simple,sync})box.AddThemeFontSizeOverride("font_size",20);
        sync.Toggled+=on=>{SetSync(on);SaveDisplay();};
        shake.Toggled+=on=>{prefs.ReduceShake=on;SaveDisplay();};
        simple.Toggled+=on=>{prefs.SimpleEffects=on;SaveDisplay();};
        ui.Tool(prefs.Muted?"volume-x":"volume-2",prefs.Muted?"开启音效":"静音",65,430,63,()=>{Save();prefs.Muted=!prefs.Muted;SaveDisplay();Show();},pane);
        bool full=DisplayServer.WindowGetMode()==DisplayServer.WindowMode.Fullscreen;
        ui.Tool(full?"minimize":"maximize",full?"窗口模式":"全屏",144,430,63,()=>{Save();DisplayServer.WindowSetMode(full?DisplayServer.WindowMode.Windowed:DisplayServer.WindowMode.Fullscreen);Show();},pane);
        ui.Btn("保存",329,428,248,71,()=>{Save();dialogs.CloseModal();},true,24,pane,"check");
    }
}
