using Godot;
using V=Godot.Vector2;

namespace Ember;

public partial class AimCue : Node2D
{
    readonly V[] curve=new V[25];
    V tip, direction;
    Rect2? target;
    static readonly Color Border=new("291527ed");

    public void Point(V start,V cursor,Rect2? rect) {
        target=rect;
        V delta=cursor-start;
        float bend=Math.Min(110,delta.Length()*.23f);
        var mid=(start+cursor)*.5f+delta.Normalized().Orthogonal()*bend;
        tip=cursor;direction=(cursor-mid).Normalized();
        var neck=cursor-direction*Math.Min(21,delta.Length()*.25f);
        for(int i=0;i<curve.Length;i++) {
            float t=i/(float)(curve.Length-1);
            curve[i]=start.Lerp(mid,t).Lerp(mid.Lerp(neck,t),t);
        }
        QueueRedraw();
    }
    void Arrowhead(V head,float length,Color color) {
        DrawColoredPolygon([head,head-direction.Rotated(.54f)*length,head-direction*length*.59f,
                            head-direction.Rotated(-.54f)*length],color);
    }
    public override void _Draw() {
        var rim=target!=null?new Color("6df993"):new Color("ff6b41");
        if(target is {} rect) {
            for(int i=0;i<4;i++) {
                float a=Mathf.Pi*.5f*i;
                float r=rect.Size.Y*.5f+6;
                DrawArc(rect.GetCenter(),r,a-.42f,a+.42f,24,Border,9,true);
                DrawArc(rect.GetCenter(),r,a-.42f,a+.42f,24,rim,5,true);
            }
        }
        DrawPolyline(curve,new Color(rim,.23f),23,true);
        DrawPolyline(curve,Border,12,true);
        DrawPolyline(curve,rim,7,true);
        DrawPolyline(curve,new Color("fff5c8"),2,true);
        DrawCircle(curve[0],11,Border);DrawCircle(curve[0],7,rim);
        Arrowhead(tip+direction*6,44,Border);
        Arrowhead(tip,33,rim);
    }
}
