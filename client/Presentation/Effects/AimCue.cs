using Godot;
using V=Godot.Vector2;

namespace Ember;

public partial class AimCue : Node2D
{
    readonly V[] curve=new V[37];
    readonly V[] shadow=new V[37];
    V tip, direction;
    Rect2? target;
    float distance,phase,lockOn;
    static readonly Color Border=new("201321f2"),Brass=new("b26427"),Gold=new("ffd386"),Pearl=new("fffad5");

    public override void _Process(double delta) {
        phase=(phase+(float)delta)%16;
        lockOn=Mathf.MoveToward(lockOn,target==null?0:1,(float)delta*7.5f);
        QueueRedraw();
    }

    public void Point(V start,V cursor,Rect2? rect) {
        if(target!=rect)lockOn=0;
        target=rect;
        // A slight magnetic pull makes the selected character legible without moving the cursor.
        tip=rect is {} box?cursor.Lerp(box.GetCenter(),.35f):cursor;
        V delta=tip-start;distance=delta.Length();
        if(distance<8)return;
        float bend=Math.Min(110,delta.Length()*.23f);
        var mid=(start+tip)*.5f+delta.Normalized().Orthogonal()*bend;
        direction=(tip-mid).Normalized();
        var neck=tip-direction*Math.Min(22,distance*.27f);
        for(int i=0;i<curve.Length;i++) {
            float t=i/(float)(curve.Length-1);
            curve[i]=start.Lerp(mid,t).Lerp(mid.Lerp(neck,t),t);
            shadow[i]=curve[i]+new V(3,7+4*Mathf.Sin(Mathf.Pi*t));
        }
        QueueRedraw();
    }
    void Facet(V p,V axis,float length,float width,Color color) {
        var w=axis.Orthogonal()*width;
        DrawColoredPolygon([p+axis*length,p+w,p-axis*length,p-w],color);
    }
    void Reticle(Rect2 box,Color tint) {
        var center=box.GetCenter();
        float r=box.Size.Y*.5f+5+14*(1-lockOn)*(1-lockOn);
        for(int i=0;i<4;i++) {
            float a=Mathf.Pi*.5f*i+.48f*(1-lockOn);
            var axis=V.FromAngle(a);
            DrawArc(center,r,a-.31f,a+.31f,18,Border,7,true);
            DrawArc(center,r,a-.30f,a+.30f,18,Gold,3,true);
            DrawArc(center,r-5,a-.38f,a+.38f,18,tint,1.8f,true);
            var pointer=center+axis*r;
            Facet(pointer,axis,12,7,Border);Facet(pointer,axis,10,5,Gold);Facet(pointer,axis,7,3,tint);
            for(int j=0;j<3;j++) {
                var tick=V.FromAngle(a+.66f+j*.12f+phase*Mathf.Tau/8);
                DrawLine(center+tick*(r-2),center+tick*(r+3),new Color(tint,.78f-j*.22f),2,true);
            }
        }
    }
    public override void _Draw() {
        if(distance<8)return;
        var rim=target!=null?new Color("56ffd2"):new Color("ff6a38");
        if(target is {} rect)Reticle(rect,rim);
        DrawPolyline(shadow,new Color("08091975"),12,true);
        DrawPolyline(curve,new Color(rim,.19f),17,true);
        DrawPolyline(curve,Border,10,true);
        DrawPolyline(curve,Brass,7.5f,true);
        DrawPolyline(curve,rim,5,true);
        DrawPolyline(curve,Pearl,1.6f,true);
        int segments=Math.Max(1,(int)(distance/47));
        for(int i=0;i<segments;i++) {
            float t=(i+phase*2%1)/segments;
            float along=t*(curve.Length-1);
            int k=Math.Min(curve.Length-2,(int)along);
            var center=curve[k].Lerp(curve[k+1],along-k);
            var axis=(curve[k+1]-curve[k]).Normalized();
            float radius=Math.Min(1,Math.Min(t,1-t)*10);
            if(radius<.12f || axis==V.Zero)continue;
            Facet(center,axis,11*radius,5*radius,Border);
            Facet(center,axis,9*radius,3.9f*radius,Gold);
            Facet(center,axis,6*radius,2.6f*radius,Pearl);
        }
        DrawCircle(curve[0],11,Border);DrawCircle(curve[0],9,Gold);DrawCircle(curve[0],7,Border);
        Facet(curve[0],V.Up,7,5,rim);
        float size=Math.Min(1,distance/68);
        var head=tip+direction*5*size;
        foreach(int side in new[]{-1,1}) {
            var wing=direction.Rotated(side*.5f)*size;
            DrawColoredPolygon([head,head-wing*47,head-direction*size*23],Border);
            DrawColoredPolygon([tip,tip-wing*36,tip-direction*size*20],side>0?Gold:Brass);
            DrawLine(tip,tip-wing*36,Pearl,1.7f,true);
        }
        Facet(tip-direction*size*15,direction,13*size,6*size,Border);
        Facet(tip-direction*size*15,direction,10*size,4*size,rim);
    }
}
