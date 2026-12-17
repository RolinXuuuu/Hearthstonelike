using static Ember.Presentation.Palette;
using Ember.Model;
using Godot;

namespace Ember.UI;

internal sealed class AccountDialog(UiCanvas ui,UiDialogs dialogs)
{
    public void SignIn(Action<string,string,bool,Label> submit,bool register=false,string name="") {
        var frame=dialogs.Dialog(register?"创建账号":"账号登录",604,register?535:452);
        var user=ui.Field(name,"账号  ·  3 至 16 个字符",70,109,464,58,16,frame);
        var pass=ui.Field("","密码  ·  至少 8 个字符",70,185,464,58,128,frame);
        pass.Secret=true;
        LineEdit? confirm=null;
        if(register) {
            confirm=ui.Field("","再次输入密码",70,261,464,58,128,frame);
            confirm.Secret=true;
        }
        int y=register?332:256;
        var note=ui.Text("",35,y,534,42,18,Coral,frame);
        void Send() {
            if(confirm!=null && pass.Text!=confirm.Text){note.Text="两次输入的密码不同";return;}
            note.Text="正在连接…";
            submit(user.Text.Trim(),pass.Text,register,note);
        }
        user.TextSubmitted+=_=>pass.GrabFocus();
        pass.TextSubmitted+=_=>{if(confirm==null) Send();else confirm.GrabFocus();};
        if(confirm!=null)confirm.TextSubmitted+=_=>Send();
        ui.Btn(register?"注册并登录":"登录",70,y+51,464,65,Send,true,24,frame,"log-in");
        var toggle=ui.Hit(147,y+122,310,48,()=>SignIn(submit,!register,user.Text),frame);
        ui.Text(register?"已有账号，返回登录":"首次游玩？注册账号",0,0,310,48,19,Gold,toggle);
        toggle.MouseEntered+=()=>toggle.Modulate=Jade;
        toggle.MouseExited+=()=>toggle.Modulate=Colors.White;
        user.GrabFocus();
    }

    public void Show(Profile p,Action refresh,Action logout) {
        var frame=dialogs.Dialog("玩家档案",594,387);
        ui.Text(p.Username,40,92,514,60,29,Ivory,frame,face:ui.Fonts.Bold);
        ui.Text($"{p.Gold} 金币      ·      {p.Owned.Count} 种卡牌      ·      {p.Decks.Count} 套牌",40,158,514,50,21,Gold,frame);
        ui.Btn("同步存档",62,247,223,68,()=>{dialogs.CloseModal();refresh();},true,22,frame,"rotate-ccw");
        ui.Btn("退出账号",309,247,223,68,()=>{dialogs.CloseModal();logout();},false,22,frame,"arrow-left");
    }
}
