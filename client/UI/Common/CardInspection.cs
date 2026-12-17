using static Ember.Presentation.Palette;
using Ember.Model;
using Ember.Presentation;
using Godot;

namespace Ember.UI;

internal sealed partial class CardRenderer
{
    public Node3D TwoSided(Node3D holder,Card card) {
        var spindle=new Node3D{Name="Spindle"};holder.AddChild(spindle);
        var print=DisplayCard(spindle,card);print.Position=new(0,0,.052f);
        var reverse=MountCard(spindle,null,card.Faction,null);
        reverse.Rotation=new(0,Mathf.Pi,0);reverse.Position=new(0,0,-.052f);
        return spindle;
    }
    SubViewport Typeset(Node host,Card card) {
        var print=new SubViewport{Name="Typeset",Size=new(528,720),TransparentBg=true,Disable3D=true,
            GuiDisableInput=true,RenderTargetUpdateMode=SubViewport.UpdateMode.Once};
        host.AddChild(print);
        var canvas=new Control{Size=new(480,677),Position=new(24,22)};print.AddChild(canvas);
        Print(card,480,canvas);
        return print;
    }
    public Node3D DisplayCard(Node3D holder,Card card)=>MountCard(holder,card,card.Faction,Typeset(holder,card));

    // A concealed play gets only the physical reverse. No face, text or texture is requested.
    public (Node3D model,TextureRect image) Emboss(Control host,Card? card,int suit,bool inspect) {
        var print=card==null?null:Typeset(host,card);
        var studio=new SubViewport{Name=inspect?"CardStudio":"FlightStudio",Size=inspect?new(540,708):new(360,472),TransparentBg=true,OwnWorld3D=true,
            GuiDisableInput=true,Msaa3D=Viewport.Msaa.Msaa2X,RenderTargetUpdateMode=SubViewport.UpdateMode.WhenVisible};
        host.AddChild(studio);
        studio.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=3.87f,Position=Vector3.Back*8,Current=true});
        Foundry.Light(studio).ShadowEnabled=false;
        var frame=MountCard(studio,card,suit,print);
        var image=ui.Put(new TextureRect{Texture=studio.GetTexture(),ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            MouseFilter=Control.MouseFilterEnum.Ignore},0,0,host.Size.X,host.Size.Y,host);
        return (frame,image);
    }
    Node3D MountCard(Node host,Card? card,int suit,SubViewport? print) {
        var finish=Foundry.Alloy();
        finish.SetShaderParameter("enamel",suit==0?new Color("515464"):Ink.Lerp(Accent(suit),.52f));
        var frame=Foundry.Mount(host,card==null?"Reverse":"Card",finish);
        frame.Name=card==null?"Reverse":$"Print{card.Id}";
        if(card==null)return frame;
        var window=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/portrait.gdshader")};
        window.SetShaderParameter("art",ui.Assets.Texture($"Art/{card.Id}"));
        window.SetShaderParameter("oval",card.Kind=="unit");
        window.SetShaderParameter("foil",card.Rarity switch {"LEGENDARY"=>1f,"EPIC"=>.74f,"RARE"=>.42f,_=>.1f});
        frame.AddChild(new MeshInstance3D{Name="Glass",Mesh=new QuadMesh{Size=new(card.Kind=="unit"?1.82f:1.94f,1.46f)},
            CastShadow=GeometryInstance3D.ShadowCastingSetting.Off,Position=new(0,.83f,.194f),MaterialOverride=window});
        frame.AddChild(new MeshInstance3D{Name="Inscriptions",Mesh=new QuadMesh{Size=new(2.64f,3.6f)},Position=Vector3.Back*.353f,
            CastShadow=GeometryInstance3D.ShadowCastingSetting.Off,
            MaterialOverride=new StandardMaterial3D{AlbedoTexture=print!.GetTexture(),ShadingMode=BaseMaterial3D.ShadingModeEnum.Unshaded,
                Transparency=BaseMaterial3D.TransparencyEnum.Alpha,TextureFilter=BaseMaterial3D.TextureFilterEnum.Linear}});
        return frame;
    }
}

internal sealed partial class CardInspection : Control
{
    Node3D frame=null!;
    Vector3 aim;

    public void Build(UiCanvas ui,CardRenderer prints,Card card,bool hand) {
        Name="Inspection";MouseFilter=MouseFilterEnum.Ignore;ZIndex=45;PivotOffset=Size*.5f;
        ui.Shadow(45,52,276,391,this,blur:27);
        frame=prints.Emboss(this,card,card.Faction,true).model;
        frame.Rotation=new(.24f,-.32f,.09f);
        var tween=CreateTween().SetParallel().SetEase(Tween.EaseType.Out).SetTrans(Tween.TransitionType.Cubic);
        tween.TweenProperty(this,"scale",Vector2.One,.17).From(Vector2.One*.72f);
        tween.TweenProperty(this,"position:y",Position.Y,.17).From(Position.Y+(hand?103:20));
    }

    public void Track(Vector2 uv) {
        var p=uv.Clamp(Vector2.Zero,Vector2.One)-Vector2.One*.5f;
        aim=new(-p.Y*.33f,-p.X*.47f,-p.X*.05f);
    }

    public override void _Process(double delta) {
        frame.Rotation=frame.Rotation.Lerp(aim,1-Mathf.Exp(-19*(float)delta));
    }
}
