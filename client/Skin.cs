using Godot;
using V=Godot.Vector2;

namespace Ember;

public partial class Main
{
    static readonly Color Ink=new("15111c"), Naval=new("20314b"), Wine=new("682e37"),
        Gold=new("ffce71"), Brass=new("ca9652"), Ivory=new("fff3d5"), Dim=new("d5c2a8"),
        Aqua=new("78e7ff"), Jade=new("a6fa8c"), Coral=new("ff9873"), Parchment=new("f8d8a0");
    readonly Dictionary<string,Texture2D> textures=[];
    readonly Dictionary<(V,Color,Color,float,float,bool,bool,bool),ShaderMaterial> metals=[];
    readonly Dictionary<string,AudioStream> sounds=[];
    readonly AudioStreamPlayer[] channels=new AudioStreamPlayer[8];
    int channel;
    bool muted;
    double lastHover;
    Font titleFont=null!,bold=null!,digits=null!;
    Shader metal=null!;
    void InitSkin() {
        Theme=new Theme {DefaultFont=new SystemFont {FontNames=["Microsoft YaHei UI","Microsoft YaHei","Noto Sans CJK SC","Arial"]}};
        bold=new SystemFont{FontNames=["Microsoft YaHei","Microsoft YaHei UI","Arial"],FontWeight=700};
        titleFont=new SystemFont{FontNames=["STKaiti","KaiTi","Microsoft YaHei"],FontWeight=700};
        digits=new SystemFont{FontNames=["Georgia","Cambria","Arial"],FontWeight=750};
        metal=GD.Load<Shader>("res://Art/metal.gdshader");
        for(int i=0;i<channels.Length;i++) AddChild(channels[i]=new AudioStreamPlayer());
    }
    void Sound(string id,float volume=-12) {
        if(muted || Args.Contains("--autoplay")) return;
        if(id.EndsWith("hover")) { if(elapsed-lastHover<.085) return; lastHover=elapsed; }
        var key=id.StartsWith("f1_")?id:"ui_"+id;
        if(!sounds.TryGetValue(key,out var s)) sounds[key]=s=GD.Load<AudioStream>($"res://Media/Sfx/sfx_{key}.ogg");
        var audio=channels[channel++%channels.Length];audio.Stream=s;audio.VolumeDb=volume;audio.Play();
    }
    Texture2D Texture(string key) {
        if(!textures.TryGetValue(key,out var pic)) {
            var suffix=key.StartsWith("Icons/")?"png":"webp";
            var path=$"res://Media/{key}.{suffix}";
            if(key.StartsWith("Art/") && !ResourceLoader.Exists(path)) path="res://Media/UI/back.webp";
            textures[key]=pic=GD.Load<Texture2D>(path);
        }
        return pic;
    }
    T Put<T>(T c,float x,float y,float w,float h,Control? parent=null) where T:Control {
        (parent??stage).AddChild(c); c.Position=new(x,y); c.Size=new(w,h);return c;
    }
    Control Group(float x,float y,float w,float h,Control? parent=null) =>
        Put(new Control{MouseFilter=MouseFilterEnum.Ignore,PivotOffset=new(w*.5f,h*.5f)},x,y,w,h,parent);
    TextureRect Art(string key,float x,float y,float w,float h,Control? parent=null, Color? tint=null) =>
        Put(new TextureRect{Texture=Texture(key),ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            StretchMode=TextureRect.StretchModeEnum.Scale,MouseFilter=MouseFilterEnum.Ignore,SelfModulate=tint??Colors.White},x,y,w,h,parent);
    TextureRect Icon(string key,float x,float y,float size,Control? parent=null,Color? color=null) =>
        Art("Icons/"+key,x,y,size,size,parent,color??Gold);
    Control Plate(float x,float y,float w,float h,Color fill,Control? parent=null,float cut=11,float lip=5,
                  bool round=false, Color? trim=null, string? picture=null,bool lit=false) {
        Color border=trim??Brass;
        var key=(new V(w,h),fill,border,cut,lip,round,picture!=null,lit);
        if(!metals.TryGetValue(key,out var material)) {
            metals[key]=material=new ShaderMaterial{Shader=metal};
            material.SetShaderParameter("extent",new V(w,h));material.SetShaderParameter("base",fill);
            material.SetShaderParameter("rim",border);material.SetShaderParameter("cut",cut);
            material.SetShaderParameter("lip",lip);material.SetShaderParameter("round_shape",round);
            material.SetShaderParameter("portrait",picture!=null);material.SetShaderParameter("lit",lit);
        }
        Control c=picture!=null?Art(picture,x,y,w,h,parent):RectAt(x,y,w,h,Colors.White,parent);
        c.Material=material;return c;
    }
    ColorRect RectAt(float x,float y,float w,float h,Color color,Control? parent=null) =>
        Put(new ColorRect{Color=color,MouseFilter=MouseFilterEnum.Ignore},x,y,w,h,parent);
    void Shadow(float x,float y,float w,float h,Control? parent=null,bool round=false,Color? glow=null,int blur=16) {
        var p=Put(new Panel{MouseFilter=MouseFilterEnum.Ignore},x+3,y+3,w-6,h-6,parent);
        var box=new StyleBoxFlat{BgColor=glow==null?new Color(Ink,.46f):new Color(glow.Value,.52f),
            ShadowColor=glow??new Color("100916b9"),ShadowOffset=glow==null?new V(1,5):V.Zero,ShadowSize=blur};
        box.SetCornerRadiusAll(round?(int)(Math.Min(w,h)*.5f):10);
        p.AddThemeStyleboxOverride("panel",box);
    }
    Label Text(string text,float x,float y,float w,float h,int font=22,Color? color=null,Control? parent=null,
               HorizontalAlignment align=HorizontalAlignment.Center,Font? face=null,int outline=0) {
        var l=Put(new Label{Text=text,VerticalAlignment=VerticalAlignment.Center,HorizontalAlignment=align,
            MouseFilter=MouseFilterEnum.Ignore,ClipText=true},x,y,w,h,parent);
        l.AddThemeFontSizeOverride("font_size",font);l.AddThemeColorOverride("font_color",color??Ivory);
        if(face!=null) l.AddThemeFontOverride("font",face);
        if(outline>0) {
            l.AddThemeColorOverride("font_outline_color",Ink); l.AddThemeConstantOverride("outline_size",outline);
            l.AddThemeConstantOverride("shadow_offset_y",Math.Max(2,outline/2));l.AddThemeColorOverride("font_shadow_color",new Color("160c0cca"));
        }
        l.Size=new(w,h);return l;
    }
    Button Hit(float x,float y,float w,float h,Action? action=null,Control? parent=null) {
        var b=Put(new Button{FocusMode=FocusModeEnum.None,MouseDefaultCursorShape=CursorShape.PointingHand,
            PivotOffset=new(w/2,h/2),Flat=true},x,y,w,h,parent);
        foreach(var state in new[]{"normal","pressed","hover","hover_pressed","disabled","focus"}) b.AddThemeStyleboxOverride(state,new StyleBoxEmpty());
        if(action!=null) b.Pressed+=action;
        return b;
    }
    Button Btn(string text,float x,float y,float w,float h,Action act,bool accent=false,int font=21,Control? parent=null,
               string? icon=null,bool round=false) {
        var b=Hit(x,y,w,h,()=>{Sound("select");act();},parent);
        Shadow(0,0,w,h,b,round,blur:9);
        Plate(0,0,w,h,accent?new Color("ad4c1a"):Naval,b,Math.Min(h*.31f,20),h>55?7:4,round,accent?Gold:Brass);
        var pad=icon==null || text==""?0:font*1.35f;
        if(icon!=null) {
            var size=Math.Min(font+5,h*.56f);
            Icon(icon,text==""?(w-size)/2:Math.Max(8,(w-pad-font*text.Length)/2),(h-size)/2,size,b,accent?Ivory:Gold);
        }
        if(text!="")Text(text,pad,0,w-pad,h,font,accent?Ivory:new Color("ffe5ae"),b,face:bold,outline:3);
        Tween? hover=null;
        void ScaleTo(float amount) {
            hover?.Kill();hover=b.CreateTween();hover.TweenProperty(b,"scale",V.One*amount,.105).SetTrans(Tween.TransitionType.Quad);
        }
        b.MouseEntered+=()=>{if(!b.Disabled){b.Modulate=new Color(1.22f,1.16f,1.1f);ScaleTo(1.035f);Sound("menu_hover",-23);}};
        b.MouseExited+=()=>{if(!b.Disabled){b.Modulate=Colors.White; ScaleTo(1);}};
        b.ButtonDown+=()=>ScaleTo(.953f);
        b.ButtonUp+=()=>ScaleTo(1);
        return b;
    }
    Button Tool(string icon,string tip,float x,float y,float size,Action action,Control? parent=null,bool selected=false) {
        var b=Btn("",x,y,size,size,action,selected,(int)(size*.45f),parent,icon,true);b.TooltipText=tip;return b;
    }
    static void Disable(Button b,bool value=true) {
        b.Disabled=value;b.Modulate=value?new Color(.65f,.66f,.72f,.73f):Colors.White;
        if(value)b.MouseDefaultCursorShape=CursorShape.Arrow;
    }
    LineEdit Field(string value,string placeholder,float x,float y,float w,float h,int limit=64,Control? parent=null) {
        var f=Put(new LineEdit{Text=value,PlaceholderText=placeholder,MaxLength=limit,Alignment=HorizontalAlignment.Center,
            ClearButtonEnabled=true},x,y,w,h,parent);
        f.AddThemeFontSizeOverride("font_size",20);f.AddThemeColorOverride("font_color",Ivory);
        f.AddThemeColorOverride("font_placeholder_color",Dim);
        foreach(var state in new[]{"normal","focus"}) {
            var style=new StyleBoxFlat{BgColor=new Color("110f18e5"),BorderColor=state=="normal"?Brass:Gold};
            style.SetBorderWidthAll(state=="normal"?1:2);style.SetCornerRadiusAll(5);style.SetContentMarginAll(6);
            f.AddThemeStyleboxOverride(state,style);
        }
        return f;
    }
}
