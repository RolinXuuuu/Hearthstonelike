using Ember.Model;
using Ember.Precheck;
using Godot;
using static Godot.GodotObject;
using V=Godot.Vector2;

namespace Ember.Presentation;

internal sealed class PlacementGuide
{
    readonly (int id,Node3D? model)[] row;
    readonly Action<int,float> move;
    readonly float[] current;
    readonly Control card,pad;
    readonly float[] start;
    Tween? slide;
    public int Instance {get;}
    public int Slot {get;private set;}=-1;
    public V Center=>BattleStage3D.UnitCenter(true,Slot,row.Length+1);

    public PlacementGuide(IBattleSurface ui,BattleStage3D stage,Action<int,float> move,
                          IEnumerable<int> ids,Card print,int instance) {
        Instance=instance;
        this.move=move;
        row=ids.Select(id=>(id,stage.Get(id)?.Root)).ToArray();
        current=Enumerable.Range(0,row.Length).Select(i=>BattleChecks.SlotX(i,row.Length)).ToArray();
        start=new float[row.Length];
        pad=ui.RectAt(0,0,194,208,Colors.White);pad.Name="LandingPad";pad.ZIndex=35;
        pad.Material=new ShaderMaterial{Shader=GD.Load<Shader>("res://Presentation/Shaders/landing.gdshader")};
        pad.Hide();
        card=ui.Face(print,0,0,166,ui.Stage);
        card.Name="CarriedCard";card.ZIndex=36;card.Hide();
    }
    public void Track(V point) {
        int next=BattleChecks.Insertion(point.X,point.Y,row.Length);
        if(next!=Slot) {
            Slot=next;
            slide?.Kill();
            current.CopyTo(start,0);
            slide=card.CreateTween().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
            slide.TweenMethod(Callable.From<float>(u=>Arrange(u,Slot)),0f,1f,.135);
        }
        bool valid=Slot>=0;
        pad.Visible=valid;
        if(valid)pad.Position=Center-pad.Size*.5f;
        card.Show();card.Position=(valid?Center:point)-card.Size*.5f;
        card.Scale=V.One*(valid?.64f:.91f);
        card.RotationDegrees=valid?0:Math.Clamp((point.X-800)*.015f,-8,8);
        card.Modulate=new Color(1,1,1,valid?1:.7f);
    }
    void Arrange(float u,int gap) {
        for(int i=0;i<row.Length;i++) {
            var (id,model)=row[i];
            float end=gap<0?BattleChecks.SlotX(i,row.Length):BattleChecks.SlotX(i>=gap?i+1:i,row.Length+1);
            float x=Mathf.Lerp(start[i],end,u);
            current[i]=x;
            move(id,x);
            if(IsInstanceValid(model))model!.Position=BattleStage3D.Feet(new V(x,494));
        }
    }
    public void Close(bool played) {
        slide?.Kill();Arrange(1,played?Slot:-1);
        foreach(var node in new[]{pad,card})if(IsInstanceValid(node)){node.Hide();node.QueueFree();}
    }
}
