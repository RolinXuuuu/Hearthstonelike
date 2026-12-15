using Ember.Model;
using Ember.Presentation;
using Godot;

namespace Ember.UI;

internal sealed partial class CardInspection : Control
{
    Node3D frame=null!;
    Vector3 aim;

    public void Build(UiSkin ui,Card card,Texture2D illustration,Action<Control> typeset,bool hand) {
        Name="Inspection";MouseFilter=MouseFilterEnum.Ignore;ZIndex=45;PivotOffset=Size*.5f;
        // Only the variable ink and gems are printed. The relief and illustration keep their own depth.
        var print=new SubViewport{Name="Typeset",Size=new(528,720),TransparentBg=true,Disable3D=true,
            GuiDisableInput=true,RenderTargetUpdateMode=SubViewport.UpdateMode.Once};
        AddChild(print);
        var canvas=new Control{Size=new(480,677),Position=new(24,22)};print.AddChild(canvas);
        typeset(canvas);
        var studio=new SubViewport{Name="CardStudio",Size=new(540,708),TransparentBg=true,OwnWorld3D=true,
            GuiDisableInput=true,Msaa3D=Viewport.Msaa.Msaa2X,RenderTargetUpdateMode=SubViewport.UpdateMode.WhenVisible};
        AddChild(studio);
        studio.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=3.87f,Position=Vector3.Back*8,Current=true});
        Foundry.Light(studio).ShadowEnabled=false;
        var finish=Foundry.Alloy();
        finish.SetShaderParameter("enamel",card.Faction==0?new Color("515464"):UiSkin.Ink.Lerp(UiSkin.Accent(card.Faction),.52f));
        frame=Foundry.Mount(studio,"Card",finish);
        frame.Name=$"Print{card.Id}";frame.Rotation=new(.24f,-.32f,.09f);
        var window=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/portrait.gdshader")};
        window.SetShaderParameter("art",illustration);
        window.SetShaderParameter("oval",card.Kind=="unit");
        window.SetShaderParameter("foil",card.Rarity switch {"LEGENDARY"=>1f,"EPIC"=>.74f,"RARE"=>.42f,_=>.1f});
        frame.AddChild(new MeshInstance3D{Name="Glass",Mesh=new QuadMesh{Size=new(card.Kind=="unit"?1.82f:1.94f,1.46f)},
            Position=new(0,.83f,.194f),MaterialOverride=window});
        frame.AddChild(new MeshInstance3D{Name="Inscriptions",Mesh=new QuadMesh{Size=new(2.64f,3.6f)},Position=Vector3.Back*.353f,
            MaterialOverride=new StandardMaterial3D{AlbedoTexture=print.GetTexture(),ShadingMode=BaseMaterial3D.ShadingModeEnum.Unshaded,
                Transparency=BaseMaterial3D.TransparencyEnum.Alpha,TextureFilter=BaseMaterial3D.TextureFilterEnum.Linear}});
        ui.Shadow(45,52,276,391,this,blur:27);
        ui.Put(new TextureRect{Texture=studio.GetTexture(),ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            MouseFilter=MouseFilterEnum.Ignore},0,0,Size.X,Size.Y,this);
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
