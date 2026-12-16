using Godot;
using V=Godot.Vector2;

namespace Ember.Presentation;

public partial class EffectPulse : Node2D
{
    Preset fx=null!;
    float t;
    int particles;
    V start,end;
    V[]? targets;
    bool travelling;
    Color color;
    public void Begin(Preset preset,V from,V to,bool launch,int density,V[]? hits) {
        fx=preset;color=new Color(fx.Color);start=from;end=to;travelling=launch;
        targets=hits;particles=density;Show();Sample(0);
    }
    public void Sample(float progress){t=progress;QueueRedraw();}
    static V Dir(float angle)=>V.FromAngle(angle);
    static readonly V[] diamond=[new(0,-1),new(.42f,0),new(0,1),new(-.42f,0)];
    readonly V[] scratch=new V[4];
    void Spark(V p,float size,float tilt,Color tint) {
        if(size<1)return;
        for(int i=0;i<4;i++)scratch[i]=p+diamond[i].Rotated(tilt)*size;
        DrawColoredPolygon(scratch,tint);
    }
    void Halo(V p,float size,Color tint) {
        for(int i=7;i>=1;i--)DrawCircle(p,size*i*.25f,new Color(tint,(8-i)*.032f*tint.A));
        DrawCircle(p,size*.36f,new Color(Colors.LightYellow,tint.A));
    }
    V Flight(float u) {
        float k=Mathf.Clamp((u-.25f)/.75f,0,1);
        return start.Lerp(end,k)+V.Up*(Mathf.Sin(k*Mathf.Pi)*62);
    }
    public override void _Draw() {
        float power=fx.Power;
        if(travelling) {
            if(fx.Path==Delivery.Wave) {
                float y=Mathf.Lerp(start.Y,end.Y,t);
                for(int j=0;j<4;j++)for(int i=0;i<32;i++) {
                    float a=i*.53f+j*.62f+t*6;
                    var point=new V(319+i*31,y+Mathf.Sin(a)*25+j*10);
                    DrawArc(point,25+j*3,a,a+Mathf.Pi,9,new Color(color,.47f),5,true);
                }
            } else if(fx.Path==Delivery.Rain) {
                int count=targets is {Length:>0}?targets.Length:1;
                for(int i=0;i<Math.Max(count,particles);i++) {
                    var aim=targets is {Length:>0}?targets[i%count]:end;
                    bool primary=i<count;
                    if(!primary)aim+=Dir(i*2.4f)*(34+i%5*6);
                    var trail=new V(51+i%3*5,-117-i%4*11);
                    var p=aim+trail*((1-t)*(primary?2.45f:3.24f));
                    float radius=(primary?13:6)*power;
                    for(int j=6;j>=1;j--) {
                        var tail=p+trail*(j/6f);
                        DrawLine(tail,p,new Color(color,.19f),radius*(7-j)*.25f,true);
                    }
                    DrawLine(p+trail*.61f,p,new Color("ffdf8e"),radius*.3f,true);
                    Halo(p,radius,color);
                    Spark(p,radius*1.27f,.41f,Colors.LightYellow);
                }
            } else if(fx.Path==Delivery.Bolt) {
                for(int i=12;i>0;i--)DrawCircle(Flight(t-i*.018f),power*(14-i),new Color(color,.4f));
                var p=Flight(t);Halo(p,power*(17+6*Mathf.Sin(t*10)),color);
                if(fx.Style==Motif.Frost)Spark(p,power*23f,t*5,Colors.Azure);
            } else {
                for(int i=0;i<3;i++)DrawArc(start,9+t*(29+i*12),t*5+i*2,t*5+i*2+4,24,color,3,true);
                Halo(start,30*t,color);
            }
            return;
        }
        float fade=1-t;
        var ink=new Color(color,fade);
        float r=(1-fade*fade)*76*power;
        if(fx.Style==Motif.Strike) {
            DrawArc(end,r*.9f+.5f,-2.8f+t*3,.95f+t*3,30,ink,11*fade,true);
            DrawLine(end+new V(-r,r*.56f),end+new V(r,-r*.56f),new Color(Colors.Ivory,fade),8*fade);
        } else if(fx.Style is Motif.Portal or Motif.Ward or Motif.Rune) {
            for(int i=0;i<3;i++)DrawArc(end,r+i*7+1,t*4+i*2,t*4+i*2+5,50,ink,3,true);
            for(int i=0;i<6;i++)Spark(end+Dir(i*Mathf.Pi/3+t)*r,14*fade,t,ink);
        } else if(fx.Style==Motif.Mist) {
            for(int i=0;i<6;i++)DrawCircle(end+Dir(i+t)*r*.5f,42*fade,new Color(color,.24f*fade));
        } else DrawArc(end,r+1,0,Mathf.Tau,36,ink,5*fade,true);
        Halo(end,52*power*fade,ink);
        for(int i=0;i<particles;i++) {
            float a=i*2.39996f+.8f;
            var p=end+Dir(a)*r*(.67f+(i%5)*.14f);
            float k=(8+i%6)*power*fade;
            switch(fx.Style) {
                case Motif.Heal:
                    p.Y-=t*85;DrawLine(p-V.Up*k,p+V.Up*k,ink,4);DrawLine(p-V.Right*k,p+V.Right*k,ink,4);break;
                case Motif.Frost:case Motif.Shatter:
                    Spark(p,k*1.77f,a+1.57f,i%3==1?new Color(Colors.White,fade):ink);break;
                case Motif.Fire:case Motif.Ember:case Motif.Ash:
                    p.Y-=t*t*96;Halo(p,k,i%2==0?ink:new Color(Colors.Gold,fade));break;
                default:Spark(p,k,t*3,ink);break;
            }
        }
    }
}
