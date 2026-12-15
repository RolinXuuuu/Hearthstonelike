using Ember.UI;
using Godot;

namespace Ember.Presentation;

internal sealed class WindingKey
{
    readonly Node3D key,wheel,shutters;
    readonly ShaderMaterial brass=Foundry.Alloy(),pulse;
    Tween? spin,press;

    public WindingKey(Node3D board) {
        MeshInstance3D Part(string name)=>(MeshInstance3D)board.FindChild(name,true,false);
        var stud=Part("WindingKey");stud.MaterialOverride=brass;key=stud;
        wheel=Part("ClockWestSouth");shutters=Part("Shutters");
        pulse=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/conduit.gdshader")};
        Part("Conduit").MaterialOverride=pulse;
        shutters.Visible=false;Cruise();
    }

    void Cruise() {
        var from=wheel.Rotation.Z;
        spin=wheel.CreateTween().SetLoops();
        spin.TweenProperty(wheel,"rotation:z",from-Mathf.Tau,88).From(from);
    }

    void Push(float depth,float glow) {
        press?.Kill();
        press=key.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
        press.TweenProperty(key,"position:z",depth,.09);
        press.TweenProperty(brass,"shader_parameter/hover",glow,.09);
    }

    void Wind(UiSkin ui) {
        spin?.Kill();ui.Sound("f1_wind",-15);
        var from=wheel.Rotation.Z;
        shutters.Visible=true;
        pulse.SetShaderParameter("phase",0f);
        spin=wheel.CreateTween();
        spin.TweenMethod(Callable.From<float>(t=>{
            float turn=1-Mathf.Pow(1-t,3);
            wheel.Rotation=new(0,0,from-turn*Mathf.Tau*.82f);
            shutters.Rotation=new(0,0,from+turn*Mathf.Pi);
            shutters.Scale=Vector3.One*(.28f+.72f*Mathf.Sin(t*Mathf.Pi));
            pulse.SetShaderParameter("phase",t);
        }),0f,1f,1.18);
        spin.TweenCallback(Callable.From(()=>{shutters.Visible=false;Cruise();}));
    }

    public void Bind(UiSkin ui) {
        var button=ui.Hit(100,772,90,90);button.Name="Wind";button.TooltipText="上弦";
        bool armed=false;
        button.MouseEntered+=()=>{if(!ui.Selecting)Push(.05f,.69f);};
        button.MouseExited+=()=>{armed=false;Push(-.07f,0);};
        button.ButtonDown+=()=>{
            armed=!ui.Selecting && !ui.ModalOpen;
            if(armed)Push(-.19f,1.35f);
        };
        button.ButtonUp+=()=>Push(-.07f,0);
        button.Pressed+=()=>{
            if(armed && !ui.Selecting && !ui.ModalOpen)Wind(ui);
            armed=false;
        };
        // The HUD is replaced on every snapshot. Do not schedule a tween while leaving the tree.
        button.TreeExiting+=()=>{
            armed=false;
            if(!GodotObject.IsInstanceValid(key) || !key.IsInsideTree())return;
            press?.Kill();press=null;
            key.Position=new(key.Position.X,key.Position.Y,-.07f);
            brass.SetShaderParameter("hover",0f);
        };
    }
}
