using Godot;

namespace Ember.Presentation;

// Four independent joints; the outer model transform belongs to the desk or the battle lunge.
internal sealed partial class WardenMotion : Node
{
    readonly record struct Style(float Tempo,float Gaze,float Lift,float Swing,Vector3 Cast,Vector3 Bow);
    static Style For(int id)=>id switch {
        1=>new(1.40f,  8, .035f,  16, new( 21, -6,  1),new(38,  4,  0)),
        2=>new(1.21f, 12, .088f, -23, new(-21,-23, -7),new(26,-13, -8)),
        3=>new(1.85f, 17, .046f,  25, new( 11, 30,  7),new(29, 19, 11)),
        4=>new(1.09f,  7, .050f, -12, new(-24,  4,  1),new(33, -4, -4)),
        5=>new(1.17f,  9, .081f,  11, new( 16,-13,-14),new(25, 11,  7)),
        6=>new(1.77f, 16, .028f, -34, new( 14,-33, 12),new(33,-16,-14)),
        7=>new(1.53f, 14, .065f,  21, new(-16, 21, 14),new(24, 24,  8)),
        8=>new(1.33f, 13, .074f, -16, new( 29, 13, -8),new(36, 16, -9)),
        9=>new(1.24f, 10, .060f,  19, new(-19,-14, 10),new(27,-17, 10)),
        10=>new(2.10f, 18, .038f,-29, new( 16, 24,-15),new(34, -8,-13)),
        11=>new(.89f,  6, .023f,  12, new(-12,-17, -3),new(41,  0,  3)),
        _=>throw new InvalidDataException($"Missing motion profile for hero {id}")
    };
    readonly record struct Joints(Node3D Mask,Node3D Crest,Node3D Eyes,Node3D Chest);
    static Joints Read(Node3D model) {
        Node3D Part(string key)=>model.FindChild(key,true,false) as Node3D ?? throw new InvalidDataException($"Missing {key} in {model.Name}");
        return new(Part("Mask"),Part("Crest"),Part("Gaze"),Part("Raiment"));
    }
    Joints rig;
    Style style;
    Vector3 neck;
    float clock,phase=1,speed;
    string action="Idle";
    public static WardenMotion Attach(Node3D model,int hero,bool enter) {
        var motion=new WardenMotion{Name="WardenMotion",rig=Read(model),style=For(hero),clock=hero*.43f};
        motion.neck=motion.rig.Mask.Position;
        model.AddChild(motion);
        if(enter)motion.Play("Spawn");
        return motion;
    }
    public void Rest() {action="Idle";phase=1;Sample();}
    public void Play(string key,float rate=1) {
        if(key=="Idle")return;
        action=key;phase=0;
        speed=rate/(key switch {"Spawn"=>.68f,"Attack"=>.43f,"Cast"=>.52f,"Hit"=>.32f,_=>.35f});
        Sample();
    }
    public override void _Process(double delta) {
        clock=(clock+(float)delta*style.Tempo)%(Mathf.Tau*10);
        phase=Math.Min(1,phase+(float)delta*speed);
        if(phase>=1)action="Idle";
        Sample();
    }
    void Sample() {
        float wave=Mathf.Sin(clock),scan=Mathf.Sin(clock*.6f);
        var look=new Vector3(3.7f*wave,style.Gaze*scan,1.5f*Mathf.Cos(clock));
        var lift=wave*style.Lift;
        var chest=new Vector3(1.4f*wave,look.Y*.26f,0);
        float wind=style.Swing,tilt=0,open=1;
        if(action!="Idle") {
            float t=phase;
            float rise=Mathf.SmoothStep(0,.32f,t)*(1-Mathf.SmoothStep(.34f,1,t));
            float recoil=Mathf.Sin(t*9)*Mathf.Exp(-3.8f*t);
            float lunge=Mathf.SmoothStep(.18f,.51f,t)*(1-Mathf.SmoothStep(.51f,1,t));
            float anticipate=Mathf.Sin(Mathf.Pi*Math.Min(1,t/.43f));
            switch(action) {
                case "Spawn":
                    float entry=1-Mathf.SmoothStep(0,.78f,t);
                    look+=new Vector3(38,-wind*1.6f,-wind*.37f)*entry;
                    lift-=.28f*entry;open=1-entry;tilt=18*recoil;
                    chest.Y-=wind*entry;break;
                case "Attack":
                    look+=new Vector3(19,-wind*.58f,wind*.18f)*anticipate+new Vector3(-22,wind,-wind*.35f)*lunge;
                    chest.Y+=wind*(lunge-.65f*anticipate);lift+=.092f*(lunge-anticipate);tilt=-13*recoil;break;
                case "Cast":
                    look+=style.Cast*rise;chest.Z+=style.Cast.Z*rise*.69f;
                    lift+=.12f*rise;tilt=style.Cast.Y*.68f*rise;break;
                case "Hit":case "Block":
                    float hit=action=="Hit"?1:.54f;
                    look+=new Vector3(35,-wind*1.7f,wind*.85f)*recoil*hit;
                    chest.Z+=wind*recoil*.8f;lift-=.16f*recoil;open=1-.87f*rise*hit;tilt=25*recoil;break;
            }
        }
        rig.Mask.RotationDegrees=look;rig.Mask.Position=neck+Vector3.Up*lift;
        rig.Chest.RotationDegrees=chest;rig.Chest.Position=Vector3.Up*(.46f*lift);
        rig.Crest.RotationDegrees=new(-look.X*.18f,0,tilt*.62f+wave*1.9f);
        rig.Eyes.Scale=new(1,.04f+.96f*open,1);
    }
    public static Action<float> Award(Node3D model,int hero,bool won,bool draw) {
        var style=For(hero);var pose=style.Bow;var joints=Read(model);
        var neck=joints.Mask.Position;
        var chest=joints.Chest.Position;
        if(won || draw)return t=>{
            // The first beat follows the class casting side; the second faces the player.
            float swing=style.Swing,beat=Mathf.Sin(Mathf.Pi*t);
            float reach=beat*Mathf.Sin(Mathf.Pi*t*style.Tempo);
            float nod=Mathf.SmoothStep(.06f,.46f,t)*(1-Mathf.SmoothStep(.46f,.94f,t));
            var rest=won?new Vector3(-11,-swing*.23f,style.Cast.Z*.22f):new Vector3(0,swing*.13f,0);
            var start=won?new Vector3(27,swing,-style.Cast.Z):new Vector3(-7,-swing,style.Cast.Z*.28f);
            var look=start.Lerp(rest,t)+new Vector3(won?-17:18,style.Cast.Y*.5f,style.Cast.Z*.46f)*nod;
            joints.Mask.RotationDegrees=look;
            float lift=style.Lift*(won?1.6f:-1.1f)*nod;
            joints.Mask.Position=neck+Vector3.Up*lift;
            joints.Chest.Position=chest+Vector3.Up*(lift*.42f);
            joints.Chest.RotationDegrees=new(look.X*.18f,-swing*reach*.57f,style.Cast.Z*reach*.41f);
            joints.Crest.RotationDegrees=new(-look.X*.24f,0,swing*reach*.7f);
            joints.Eyes.Scale=new(1,won?Mathf.SmoothStep(0,.32f,t)*.92f+.08f:1-nod*.8f,1);
        };
        return t=>{
            joints.Mask.RotationDegrees=new Vector3(-7,11,0).Lerp(pose,t);
            joints.Crest.RotationDegrees=new(-pose.X*.35f*t,0,pose.Z*t);
            joints.Eyes.Scale=new(1,1-.96f*t,1);
            joints.Chest.RotationDegrees=new(pose.X*.23f*t,pose.Y*.26f*t,0);
        };
    }
}
