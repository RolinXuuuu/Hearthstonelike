using Ember.Presentation;
using Godot;
using V=Godot.Vector2;

namespace Ember.UI;

internal sealed class UiTheme
{
    public readonly Font Title,Bold,Digits;
    public UiTheme(Control root) {
        root.Theme=new Theme {DefaultFont=new SystemFont {FontNames=["Microsoft YaHei UI","Microsoft YaHei","Noto Sans CJK SC","Arial"]}};
        Bold=new SystemFont{FontNames=["Microsoft YaHei","Microsoft YaHei UI","Arial"],FontWeight=700};
        Title=new SystemFont{FontNames=["STKaiti","KaiTi","Microsoft YaHei"],FontWeight=700};
        Digits=new SystemFont{FontNames=["Georgia","Cambria","Arial"],FontWeight=750};
    }
}

internal sealed class UiAssets
{
    readonly Dictionary<string,Texture2D> textures=[];
    internal readonly CardIllustrations Illustrations=new();
    readonly Dictionary<(V,Color,Color,float,float,bool,bool,bool),ShaderMaterial> metals=[];
    readonly Shader metal=GD.Load<Shader>("res://Presentation/Shaders/metal.gdshader");

    public Texture2D Texture(string key) {
        if(key.StartsWith("Art/",StringComparison.Ordinal) && int.TryParse(key.AsSpan(4),out int id) &&
           Illustrations.Get(id) is {} art) return art;
        if(!textures.TryGetValue(key,out var pic)) {
            var suffix=key.StartsWith("Icons/")?"png":"webp";
            var path=$"res://Media/{key}.{suffix}";
            if(key.StartsWith("Art/") && !ResourceLoader.Exists(path)) path="res://Media/UI/back.webp";
            textures[key]=pic=GD.Load<Texture2D>(path);
        }
        return pic;
    }

    public ShaderMaterial Plate(V extent,Color fill,Color border,float cut,float lip,bool round,bool portrait,bool lit) {
        var key=(extent,fill,border,cut,lip,round,portrait,lit);
        if(!metals.TryGetValue(key,out var material)) {
            metals[key]=material=new ShaderMaterial{Shader=metal};
            material.SetShaderParameter("extent",extent);material.SetShaderParameter("base",fill);
            material.SetShaderParameter("rim",border);material.SetShaderParameter("cut",cut);
            material.SetShaderParameter("lip",lip);material.SetShaderParameter("round_shape",round);
            material.SetShaderParameter("portrait",portrait);material.SetShaderParameter("lit",lit);
        }
        return material;
    }
}
