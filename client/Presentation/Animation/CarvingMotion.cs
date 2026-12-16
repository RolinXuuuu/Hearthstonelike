using Godot;

namespace Ember.Presentation;

// The socket and the HUD follow the authoritative move. Only the figure inside the rim poses.
internal sealed partial class CarvingMotion : Node
{
    readonly record struct Style(float Beat,float Scan,float Breath,Vector3 Wind,Vector3 Strike,
                                 Vector3 Guard,float Weight,float Swing);
    static Style Profile(int id)=>id switch {
        1000648=>new(2.78f,4,.021f,new(18,-6,-4),new(-23,6,3),new(12,6,-6),.76f,11),
        1069668=>new(1.91f,10,.012f,new(8,23,13),new(-11,-19,-11),new(4,-20,8),.55f,-19),
        1000090=>new(1.45f,5,.026f,new(-17,-14,-6),new(19,12,6),new(15,-8,0),1.32f,8),
        1069542=>new(1.76f,8,.01f,new(9,16,4),new(-8,-14,-5),new(16,13,6),1.06f,-14),
        _=>throw new InvalidDataException($"Missing carving motion for {id}")
    };
    Node3D torso=null!,face=null!,detail=null!;
    Style style;
    float clock,phase=1,rate,focus;
    Vector2 direction,aim;
    string action="Idle";
    bool frozen,braced;
    public static CarvingMotion Attach(Node3D carving,int id) {
        Node3D Joint(string key)=>carving.FindChild(key,true,false) as Node3D ??
            throw new InvalidDataException($"Missing {key} in {carving.Name}");
        var motion=new CarvingMotion{Name="CarvingMotion",style=Profile(id),torso=Joint("Torso"),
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
        Pose(detail,new(0,.04f,.43f),trim,Vector3.Zero);
    }
}
