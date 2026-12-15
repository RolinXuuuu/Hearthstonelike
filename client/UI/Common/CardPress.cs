using Ember.Presentation;
using Godot;

namespace Ember.UI;

internal sealed class CardPress
{
    const int Width=360,Height=508,Columns=4;
    readonly Dictionary<int,AtlasTexture> faces=[];
    public CardPress(Node host,bool back) {
        int rows=(UiSkin.Factions.Count+Columns-1)/Columns;
        var view=new SubViewport{Size=new(Columns*Width,rows*Height),TransparentBg=true,OwnWorld3D=true,
            GuiDisableInput=true,RenderTargetUpdateMode=SubViewport.UpdateMode.Once,Msaa3D=Viewport.Msaa.Msaa2X};
        host.AddChild(view);
        view.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=3.385f*rows,
            Position=Vector3.Back*12,Current=true});
        var key=Foundry.Light(view);key.ShadowEnabled=false;
        var master=Foundry.Mount(view,back?"Reverse":"Card",Foundry.Alloy());
        int index=0;
        foreach(var hero in UiSkin.Factions.Keys) {
            int x=index%Columns,y=index/Columns;
            var setting=Foundry.Alloy();
            var hue=hero==0?new Color("515464"):UiSkin.Ink.Lerp(UiSkin.Accent(hero),.52f);
            setting.SetShaderParameter("enamel",hue);
            var part=index==0?master:(Node3D)master.Duplicate();
            if(index!=0)view.AddChild(part);
            foreach(MeshInstance3D mesh in part.FindChildren("*","MeshInstance3D",true,false))mesh.MaterialOverride=setting;
            part.Position=new(2.4f*(x-(Columns-1)*.5f),3.385f*((rows-1)*.5f-y),0);
            faces.Add(hero,new AtlasTexture{Atlas=view.GetTexture(),Region=new(x*Width,y*Height,Width,Height),FilterClip=true});
            index++;
        }
    }
    public Texture2D this[int faction]=>faces.GetValueOrDefault(faction,faces[0]);
}

internal sealed partial class UiSkin
{
    CardPress? front,reverse;
    public void PrepareFrames()=>front??=new(root,false);
    readonly Dictionary<string,ShaderMaterial> stones=[];
    readonly Shader jewel=GD.Load<Shader>("res://Presentation/Shaders/jewel.gdshader");
    public TextureRect Sleeve(int faction,float x,float y,float w,float h,Control? parent=null)=>
        Stamp((reverse??=new(root,true))[faction],x,y,w,h,parent);
    TextureRect Stamp(Texture2D texture,float x,float y,float w,float h,Control? parent)=>
        Put(new TextureRect {Texture=texture,ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            MouseFilter=Control.MouseFilterEnum.Ignore},x,y,w,h,parent);

    void Jewel(string kind,float x,float y,float size,Control parent) {
        if(!stones.TryGetValue(kind,out var material)) {
            material=new ShaderMaterial{Shader=jewel};stones.Add(kind,material);
            var (color,sides)=kind switch {
                "energy"=>("1080d9",6),"attack"=>("f5a21c",10),"heart"=>("db2341",8),
                "armor"=>("7c99be",6),"durability"=>("dce2ec",8),
                "RARE"=>("169dff",4),"EPIC"=>("c947ff",4),"LEGENDARY"=>("ff9529",4),
                _=>("e6e6df",4)
            };
            material.SetShaderParameter("tint",new Color(color));
            material.SetShaderParameter("sides",(float)sides);
        }
        RectAt(x-size*.5f,y-size*.5f,size,size,Colors.White,parent).Material=material;
    }

    static string TypeLine(Ember.Model.Card card) {
        static string Race(string key)=>key switch {
            "BEAST"=>"野兽","DEMON"=>"恶魔","DRAENEI"=>"德莱尼","DRAGON"=>"龙","ELEMENTAL"=>"元素",
            "MECHANICAL"=>"机械","MURLOC"=>"鱼人","NAGA"=>"纳迦","PIRATE"=>"海盗","QUILBOAR"=>"野猪人",
            "TOTEM"=>"图腾","UNDEAD"=>"亡灵",_=>"随从"
        };
        if(card.Races.Length>0)return string.Join("·",card.Races.Select(Race));
        return card.School switch {
            "ARCANE"=>"奥术","FEL"=>"邪能","FIRE"=>"火焰","FROST"=>"冰霜","HOLY"=>"神圣",
            "NATURE"=>"自然","SHADOW"=>"暗影",_=>Role(card)
        };
    }
}
