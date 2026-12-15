using Godot;

namespace Ember.Presentation;

internal static class Foundry
{
    static readonly Shader Finish=GD.Load<Shader>("res://Presentation/Shaders/foundry.gdshader");
    public static ShaderMaterial Alloy(bool table=false) {
        var surface=new ShaderMaterial{Shader=Finish};
        surface.SetShaderParameter("tabletop",table);
        surface.SetShaderParameter("hover",0f);
        return surface;
    }
    public static Node3D Mount(Node parent,string part,ShaderMaterial surface) {
        var scene=GD.Load<PackedScene>($"res://Media/Foundry/{part}.glb");
        var model=scene.Instantiate<Node3D>();
        parent.AddChild(model);
        foreach(MeshInstance3D mesh in model.FindChildren("*","MeshInstance3D",true,false))
            mesh.MaterialOverride=surface;
        return model;
    }
    public static DirectionalLight3D Light(Node parent) {
        var lamp=new DirectionalLight3D {RotationDegrees=new(-25,-20,0),ShadowEnabled=true,
            DirectionalShadowMode=DirectionalLight3D.ShadowMode.Orthogonal,DirectionalShadowMaxDistance=27,
            ShadowBlur=2.2f,ShadowNormalBias=.3f,ShadowBias=.045f};
        parent.AddChild(lamp);
        return lamp;
    }
}
