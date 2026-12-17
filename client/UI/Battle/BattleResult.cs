using static Ember.Presentation.Palette;
using Ember.Presentation;
using Godot;
using View=Ember.Wire.View;

namespace Ember.UI;

internal sealed partial class BattlePage
{
    void Result(View view,bool snap) {
        // A stationary pointer can re-enter the skill button during the final HUD rebuild.
        inspector.HidePreview();pages.Selecting=true;
        int faction=view.Players[view.Side].Faction;
        bool won=view.Winner==view.Side,draw=view.Winner==2;
        var (title,cue,tint,angle)=won ? ("胜利","victory",Gold,10f) :
            draw ? ("平局","draw",Aqua,0f) : ("落败","defeat",Coral,-26f);
        var shade=ui.RectAt(0,0,1600,900,Colors.White);
        shade.Name="BattleResult";shade.ZIndex=61;shade.MouseFilter=Control.MouseFilterEnum.Stop;
        var rays=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/laurel.gdshader")};
        rays.SetShaderParameter("tint",tint);
        rays.SetShaderParameter("crest",Accent(faction));
        rays.SetShaderParameter("intensity",won?1f:draw?.58f:.34f);
        shade.Material=rays;

        // Keep the result in its own lit world: battle actors and lingering projectiles stay beneath it.
        var scene=new SubViewport{Name="Award",Size=new(1200,600),OwnWorld3D=true,TransparentBg=true,
            GuiDisableInput=true,Msaa3D=Viewport.Msaa.Msaa2X,RenderTargetUpdateMode=SubViewport.UpdateMode.Always};
        shade.AddChild(scene);
        scene.AddChild(new Camera3D{Projection=Camera3D.ProjectionType.Orthogonal,Size=6,Position=Vector3.Back*12,Current=true});
        Foundry.Light(scene);
        var finish=Foundry.Alloy();
        finish.SetShaderParameter("enamel",won?new Color("802b2a"):draw?new Color("16575c"):new Color("273244"));
        if(!won && !draw)finish.SetShaderParameter("ink",.74f);
        var medal=Foundry.Mount(scene,"Laurel",finish);
        Node3D Part(string name)=>(Node3D)medal.FindChild(name,true,false);
        var inlay=Foundry.Alloy();
        var seal=Foundry.Mount(medal,$"Seal{faction}",inlay);
        seal.Name=$"VerdictSeal{faction}";
        seal.Position=new(0,1.88f,.27f);seal.Scale=Vector3.One*.73f;
        var metal=Foundry.Alloy();
        var hero=Foundry.Mount(medal,$"Warden{faction}",metal);
        hero.Name=$"Laureate{faction}";hero.Scale=Vector3.One*.76f;
        var salute=WardenMotion.Award(hero,faction,won,draw);
        var port=Part("Port");var starboard=Part("Starboard");var gear=Part("Gear");
        var display=ui.Put(new TextureRect{Texture=scene.GetTexture(),MouseFilter=Control.MouseFilterEnum.Ignore,
            ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize},200,32,1200,600,shade);
        var caption=ui.Text(title,400,457,800,110,75,won?Gold:Ivory,shade,face:ui.Fonts.Title,outline:5);
        var stats=ui.Text($"{Leaders[faction]}  ·  {Factions[faction]}       {view.Turn} 回合   /   {view.Version} 步",
            360,589,880,52,23,Ivory,shade,face:ui.Fonts.Bold,outline:3);
        bool practice=training && code!="DEMO";
        var leave=ui.Btn("返回主界面",practice?497:655,656,290,76,backToHome,!practice,25,shade,"arrow-left");
        Button? again=null;
        if(practice) {
            again=ui.Btn("再战一局",813,656,290,76,()=>repeatPractice(view),true,25,shade,"swords");
            again.Name="RepeatPractice";
        }
        pages.Note=ui.Text("",230,754,1140,48,22,Gold,shade,face:ui.Fonts.Bold,outline:3);

        void Pose(float t) {
            float open=Mathf.SmoothStep(0,.48f,t),settle=Mathf.SmoothStep(.17f,.84f,t);
            float spark=Mathf.Exp(-Mathf.Abs(t-.48f)*14);
            float wing=Mathf.Lerp(won?-32f:20f,angle,open)+(won?4:-3)*spark;
            port.RotationDegrees=new(0,0,-wing);starboard.RotationDegrees=new(0,0,wing);
            gear.RotationDegrees=new(0,0,(won?1:-1)*107*(1-open));
            salute(settle);
            float latch=Mathf.SmoothStep(.14f,.61f,t);
            seal.RotationDegrees=new(-80*(1-latch),0,(won?49:-34)*(1-latch));
            seal.Position=new(0,1.88f-.47f*(1-latch),.27f+.25f*spark);
            inlay.SetShaderParameter("flash",spark*.64f);
            inlay.SetShaderParameter("ink",won||draw?0f:settle*.65f);
            rays.SetShaderParameter("opening",open);
            hero.Position=new(0,.12f*(open-1),.17f*open);
            metal.SetShaderParameter("ink",won||draw?0f:settle*.97f);
            finish.SetShaderParameter("flash",spark*.46f);
            rays.SetShaderParameter("pulse",spark);
            shade.SelfModulate=new Color(1,1,1,Mathf.SmoothStep(0,.26f,t));
            display.Modulate=new Color(1,1,1,Mathf.SmoothStep(0,.17f,t));
            caption.Modulate=new Color(1,1,1,Mathf.SmoothStep(.33f,.53f,t));
            stats.Modulate=leave.Modulate=new Color(1,1,1,Mathf.SmoothStep(.42f,.67f,t));
            leave.Disabled=t<.67f;
            if(again!=null){again.Modulate=leave.Modulate;again.Disabled=leave.Disabled;}
        }
        Pose(snap?1:0);
        if(snap){scene.RenderTargetUpdateMode=SubViewport.UpdateMode.Once;return;}
        ui.Sound("f1_"+cue,-9);
        var intro=shade.CreateTween();
        intro.Parallel().TweenCallback(Callable.From(()=>ui.Sound($"f1_power_{faction}",won?-19:-24))).SetDelay(.40);
        intro.Parallel().TweenMethod(Callable.From<float>(Pose),0f,1f,1);
        intro.TweenCallback(Callable.From(()=>scene.RenderTargetUpdateMode=SubViewport.UpdateMode.Once));
    }
}
