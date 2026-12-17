using Godot;

namespace Ember.Presentation;

// A single orthographic projection in design units keeps canvas hit targets and 3D sockets aligned.
internal sealed class Studio
{
    readonly Dictionary<string,PackedScene> loaded=[];
    readonly Dictionary<string,AnimationLibrary> motions=[];
    readonly Shader paint=GD.Load<Shader>("res://Presentation/Shaders/glaze.gdshader");
    public readonly QuadMesh Contact=new() { Size=new(2.28f,.97f),Material=new ShaderMaterial {
        Shader=GD.Load<Shader>("res://Presentation/Shaders/contact.gdshader") } };
    // Keep the physical render target independent of the 1600x900 hit-test grid.
    public static void Quality(SubViewport view,int level,bool smooth=false) {
        view.Size=level switch {0=>new(1280,720),1=>new(1920,1080),_=>new(2240,1260)};
        view.Msaa3D=level==2 || (level==1 && smooth)?Godot.Viewport.Msaa.Msaa2X:Godot.Viewport.Msaa.Disabled;
    }
    public static Vector3 Point(Vector2 p,float depth=0)=>new((p.X-800)*.01f,(450-p.Y)*.01f,depth);
    public static Vector2 Pixel(Vector3 p)=>new(800+100*p.X,450-100*p.Y);
    // Each GLB is independently editable. At runtime all members of a rig
    // family play the same tracks, with separate players and skeleton poses.
    public void ShareMotions(AnimationPlayer player,string family) {
        var library=player.GetAnimationLibrary("");
        if(!motions.TryGetValue(family,out var shared)) {
            library.GetAnimation("Idle").LoopMode=Animation.LoopModeEnum.Linear;
            motions.Add(family,library);
        } else if(shared!=library) {
            player.RemoveAnimationLibrary("");
            player.AddAnimationLibrary("",shared);
        }
    }
    public static SubViewport Viewport(Node host,int w,int h,float height,bool transparent=true) {
        var view=new SubViewport { Size=new(w,h),TransparentBg=transparent,OwnWorld3D=true,
            RenderTargetUpdateMode=SubViewport.UpdateMode.WhenVisible,GuiDisableInput=true };
        host.AddChild(view);
        view.AddChild(new Camera3D { Projection=Camera3D.ProjectionType.Orthogonal,Size=height,
            Position=new(0,0,16),Near=.1f,Far=36,Current=true });
        return view;
    }
    public Node3D Model(Node host,string name,out ShaderMaterial material) {
        var path=$"res://Media/Models/{name}.glb";
        if(!ResourceLoader.Exists(path))path="res://Media/Models/Characters/9001.glb";
        if(!loaded.TryGetValue(path,out var packed))loaded.Add(path,packed=GD.Load<PackedScene>(path));
        var model=packed.Instantiate<Node3D>();
        host.AddChild(model);
        material=new ShaderMaterial{Shader=paint};
        foreach(MeshInstance3D mesh in model.FindChildren("*","MeshInstance3D",true,false)) {
            mesh.MaterialOverride=material;
            mesh.CastShadow=GeometryInstance3D.ShadowCastingSetting.Off;
        }
        return model;
    }
}
