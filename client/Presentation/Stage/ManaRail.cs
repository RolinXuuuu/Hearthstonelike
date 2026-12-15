using Ember.Wire;
using Godot;

namespace Ember.Presentation;

internal sealed class ManaRail
{
    readonly Node3D mount;
    readonly Cell[] cells;
    static readonly Shader Quartz=GD.Load<Shader>("res://Presentation/Shaders/prism.gdshader");
    enum State { Empty, Spent, Active, Bonus, Locked }

    sealed class Cell
    {
        readonly MeshInstance3D gem,clamp;
        readonly ShaderMaterial material=new(){Shader=Quartz};
        State? current;
        Tween? travel;
        public Cell(Node3D root,int index) {
            MeshInstance3D Part(string key)=>root.FindChild(key+index,true,false) as MeshInstance3D
                ?? throw new InvalidDataException($"Missing mana rail component {key}{index}");
            gem=Part("Prism");clamp=Part("Lock");
            gem.MaterialOverride=material;
            material.SetShaderParameter("phase",index*.046f);
        }
        public void Sync(State next,bool snap,int order) {
            if(current==next && !snap)return;
            travel?.Kill();travel=null;
            bool fill=next is State.Active or State.Bonus;
            var (bright,dark)=next switch {
                State.Bonus=>("fff398","e38012"),State.Active=>("59ffff","0064db"),
                State.Locked=>("b05031","43182a"),_=>("5286a1","162942")
            };
            material.SetShaderParameter("bright",new Color(bright));
            material.SetShaderParameter("dark",new Color(dark));
            material.SetShaderParameter("charge",0f);
            gem.Visible=next!=State.Empty;clamp.Visible=next==State.Locked;
            float depth=fill?.20f:.144f;
            var size=Vector3.One*(fill?1:.76f);
            if(snap || current==null || !gem.Visible) {
                gem.Position=new(gem.Position.X,0,depth);gem.Scale=size;gem.Rotation=Vector3.Zero;
            } else {
                double delay=order*.018;
                travel=gem.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
                travel.TweenProperty(gem,"position:z",depth,.22).SetDelay(delay);
                travel.TweenProperty(gem,"scale",size,.22).From(size*(fill?.52f:1.24f)).SetDelay(delay);
                travel.TweenProperty(gem,"rotation:y",0f,.26).From(fill?1.38f:-.76f).SetDelay(delay);
                if(fill)travel.TweenProperty(material,"shader_parameter/charge",0f,.31).From(1f).SetDelay(delay);
                if(clamp.Visible)travel.TweenProperty(clamp,"position:y",0f,.22).From(.11f).SetDelay(delay);
            }
            if(snap || !clamp.Visible)clamp.Position=new(clamp.Position.X,0,.22f);
            current=next;
        }
    }

    public ManaRail(Node world,bool ours) {
        mount=Foundry.Mount(world,"Capacitor",Foundry.Alloy());
        mount.Name=ours?"LocalMana":"RivalMana";
        mount.Position=BattleStage3D.Feet(ours?new(1392,832):new(1318,70));
        mount.RotationDegrees=new(-6,0,0);
        cells=Enumerable.Range(0,10).Select(i=>new Cell(mount,i)).ToArray();
    }
    public void Sync(Player p,bool snap) {
        int capacity=p.Crystals-p.Locked;
        for(int i=0;i<cells.Length;i++) {
            // Bonus mana that outgrows the unlocked row must not hide a padlock.
            int slot=i>=p.Crystals?i-p.Locked:i;
            var state=i>=capacity && i<p.Crystals?State.Locked:
                slot<p.Mana?(slot<capacity?State.Active:State.Bonus):i<p.Crystals?State.Spent:State.Empty;
            cells[i].Sync(state,snap,i);
        }
    }
    public void Remove() {
        if(GodotObject.IsInstanceValid(mount)){mount.Hide();mount.QueueFree();}
    }
}
