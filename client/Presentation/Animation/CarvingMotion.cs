using Godot;

namespace Ember.Presentation;

// The socket and the HUD follow the authoritative move. Only the figure inside the rim poses.
internal sealed partial class CarvingMotion : Node
{
    readonly record struct Style(float Beat,float Scan,float Breath,Vector3 Wind,Vector3 Strike,
                                 Vector3 Guard,float Weight,float Swing);
    public static bool IsTokenSculpture(int id)=>id is 9201 or 9202 or 9239 or 9240 or >=9003 and <=9006;
    public static bool Available(int id)=>IsTokenSculpture(id) || id is 1000648 or 1069668 or 1000090 or 1069542;
    static Style Profile(int id)=>id switch {
        1000648=>new(2.78f,4,.021f,new(18,-6,-4),new(-23,6,3),new(12,6,-6),.76f,11),
        1069668=>new(1.91f,10,.012f,new(8,23,13),new(-11,-19,-11),new(4,-20,8),.55f,-19),
        1000090=>new(1.45f,5,.026f,new(-17,-14,-6),new(19,12,6),new(15,-8,0),1.32f,8),
        1069542=>new(1.76f,8,.01f,new(9,16,4),new(-8,-14,-5),new(16,13,6),1.06f,-14),
        9201=>new(2.16f,7,.016f,new(17,-13,-6),new(-18,7,7),new(12,-14,-5),.68f,19),
        9202=>new(3.07f,6,.021f,new(21,6,8),new(-31,4,-4),new(16,11,-6),.48f,-13),
        9239=>new(1.32f,8,.02f,new(-17,16,9),new(22,-21,-8),new(20,17,4),1.25f,12),
        9240=>new(3.67f,13,.025f,new(7,-26,-11),new(-12,27,15),new(18,22,6),.39f,-18),
        9003=>new(2.63f,3,.013f,new(-14,-7,2),new(21,6,-4),new(-6,-9,-10),.88f,15),
        9004=>new(1.08f,2,.005f,new(13,-2,-6),new(-15,2,0),new(-4,6,5),1.61f,-7),
        9005=>new(1.71f,4,.019f,new(7,18,7),new(-6,-17,-13),new(6,12,8),.86f,18),
        9006=>new(2.36f,5,.012f,new(9,-17,14),new(13,19,-16),new(13,-12,9),.74f,-21),
        _=>throw new InvalidDataException($"Missing carving motion for {id}")
    };
    Node3D torso=null!,face=null!,detail=null!;
    Style style;
    int subject;
    float clock,phase=1,rate,focus;
    Vector2 direction,aim;
    string action="Idle";
    bool frozen,braced;
    public static CarvingMotion Attach(Node3D carving,int id) {
        Node3D Joint(string key)=>carving.FindChild(key,true,false) as Node3D ??
            throw new InvalidDataException($"Missing {key} in {carving.Name}");
        var motion=new CarvingMotion{Name="CarvingMotion",subject=id,style=Profile(id),torso=Joint("Torso"),
            face=Joint("Face"),detail=Joint("Detail"),clock=(id%17)*.58f};
        carving.AddChild(motion);motion.Rest();return motion;
    }
    public void Rest() {
        action="Idle";phase=1;braced=false;focus=0;direction=aim=Vector2.Zero;
        Sample();
    }
    public void Freeze(bool value) {
        if(frozen==value)return;
        frozen=value;
        if(frozen)Brace(false,Vector2.Zero);
    }
    public void Brace(bool held,Vector2 heading) {
        braced=held && !frozen;
        aim=braced?heading.Normalized():Vector2.Zero;
    }
    public void Play(string key,float speed) {
        if(key=="Idle")return;
        Brace(false,Vector2.Zero);
        action=key;phase=0;
        rate=speed/(key switch {"Attack"=>.5f,"Spawn"=>.36f,"Death"=>.39f,"Cast"=>.42f,_=>.26f});
        Sample();
    }
    public override void _Process(double delta) {
        float dt=(float)delta;
        if(!frozen)clock=(clock+dt*style.Beat)%(Mathf.Tau*10);
        var ease=1-Mathf.Exp(-23*dt);
        direction=direction.Lerp(aim,ease);
        focus=Mathf.Lerp(focus,braced?1:0,ease);
        phase=Math.Min(1,phase+dt*rate);
        if(phase==1 && action!="Death")action="Idle";
        Sample();
    }
    // Each mesh was authored in the same coordinate system; rotate around the neck, not the origin.
    static void Pose(Node3D part,Vector3 pivot,Vector3 degrees,Vector3 offset) {
        var basis=Basis.FromEuler(degrees*(Mathf.Pi/180));
        part.Transform=new(basis,pivot-basis*pivot+offset);
    }
    void Sample() {
        float t=phase,wave=Mathf.Sin(clock),w=style.Weight,flourish=style.Swing;
        float breath=wave*style.Breath;
        var gaze=new Vector3(wave*2,Mathf.Cos(clock*.6f)*style.Scan,wave*1.6f);
        var head=gaze+new Vector3(direction.Y*9,direction.X*22,-direction.X*6)+style.Wind*(.25f*focus);
        var chest=new Vector3(0,direction.X*6,wave*.9f);
        var trim=new Vector3(wave*.8f,0,wave*1.8f);
        var lift=new Vector3(0,breath-.028f*focus,.091f*focus);
        var baseMove=new Vector3(0,breath*.32f,.029f*focus);
        float kick=Mathf.Sin(t*9)*Mathf.Exp(-t*4);
        switch(action) {
            case "Attack": {
                float draw=Mathf.Sin(Mathf.Pi*Math.Min(1,t/.4f));
                float thrust=Mathf.SmoothStep(.21f,.46f,t)*(1-Mathf.SmoothStep(.48f,1,t));
                head+=style.Wind*draw+style.Strike*thrust;
                chest+=(style.Strike*thrust-style.Wind*draw)*.28f;
                trim.Z+=flourish*(thrust-.53f*draw);
                lift+=new Vector3(.001f*flourish*thrust,.062f*(thrust-draw),.16f*thrust-.036f*draw);
                baseMove.Z+=.061f*thrust;break;
            }
            case "Block":case "Hit": {
                bool guard=action=="Block";
                float recoil=kick/(.55f+.45f*w);
                head+=(guard?style.Guard:new Vector3(-26,flourish*1.54f,-flourish))*recoil;
                chest+=new Vector3(guard?-16:-9,flourish*.72f,flourish*.4f)*recoil;
                trim.Z-=flourish*recoil;
                lift.Y-=.095f*recoil;lift.Z-=.08f*recoil;
                baseMove+=new Vector3(0,guard?.11f:-.025f,guard?.17f:0)*kick;break;
            }
            case "Cast": {
                float swell=Mathf.Sin(Mathf.Pi*t);
                head-=style.Guard*swell;trim.Y+=flourish*kick;
                lift+=new Vector3(0,.06f,.075f)*swell;break;
            }
            case "Spawn": {
                float rise=1-Mathf.SmoothStep(0,.81f,t);
                head+=new Vector3(18,-flourish*2,flourish*.5f)*rise;
                chest.Y-=flourish*rise;trim.Z+=flourish*kick;
                lift.Y+=.078f*kick-.23f*rise;break;
            }
            case "Death": {
                float fall=Mathf.SmoothStep(.04f,1,t);
                head+=new Vector3(34,flourish,flourish*1.5f)*fall;
                chest.Z+=flourish*.86f*fall;trim.Z-=flourish*fall;
                lift.Y-=.32f*fall;baseMove.Y-=.09f*fall;break;
            }
        }
        Pose(face,new(0,-.06f,.37f),head,lift);
        Pose(torso,new(0,-.13f,.22f),chest,baseMove);
        Vector3 pivot=new(0,.04f,.43f),shift=Vector3.Zero;
        float accent=action is "Attack" or "Cast" or "Spawn"?Mathf.Sin(t*Mathf.Pi):0;
        float expand=1;
        switch(subject) {
            case 9201: // Swing around the collar, not the centre of the bell.
                pivot=new(0,-.25f,.55f);trim.Z+=Mathf.Sin(clock*2)*8+24*accent;break;
            case 9202:
                pivot=new(0,-.19f,.48f);expand=1+.13f*wave+.15f*accent;
                shift.Y=-.018f*wave;break;
            case 9239:
                pivot=new(0,-.11f,.37f);trim.X+=4*wave+21*accent;
                shift.Y=-.035f*accent;break;
            case 9240:
                pivot=new(0,-.28f,.59f);shift.Y=.015f*Mathf.Cos(clock*2)+.045f*accent;
                trim.Z+=4*wave;break;
            case 9003:
                pivot=new(0,.12f,.37f);trim.Z+=6*Mathf.Sin(clock*2);
                expand=1+.09f*wave+.12f*accent;break;
            case 9004:
                pivot=new(0,.32f,.54f);trim.Y+=18*Mathf.Sin(clock*1.5f);shift.Z=.021f*(1+wave);break;
            case 9005:
                pivot=new(0,.26f,.42f);shift.Y=.047f*Mathf.Sin(clock*1.5f)+.064f*accent;
                trim.Z+=6*Mathf.Cos(clock);break;
            case 9006:
                pivot=new(0,.26f,.5f);trim.Z+=5*Mathf.Sin(clock*3);shift.X=.014f*Mathf.Cos(clock*5);
                shift.Z=.04f*accent;break;
        }
        Pose(detail,pivot,trim,shift);
        if(expand!=1) {
            var basis=detail.Basis.Scaled(Vector3.One*expand);
            detail.Transform=new(basis,pivot-basis*pivot+shift);
        }
    }
}
