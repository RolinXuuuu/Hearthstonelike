using Ember.Wire;
using Godot;

namespace Ember.Presentation;

internal sealed class BattlePiece
{
    static readonly ArrayMesh Lens=ConvexPortrait();
    public readonly Node3D Root=new();
    public readonly ShaderMaterial Surface=Foundry.Alloy();
    public readonly int Card;
    readonly Node3D figure;
    readonly WardenMotion? warden;
    readonly CarvingMotion? joints;
    readonly bool hero;
    readonly string frame;
    readonly IBattleSurface skin;
    int currentFlags;
    public int CurrentFlags=>currentFlags;
    public BattlePiece Recreate(Node host,int card,int flags)=>new(skin,host,card,flags,false);
    Tween? pose;
    public static string Setting(int flags)=>(flags&(int)UnitFlag.Guard)!=0?"Sentinel":(flags&(int)UnitFlag.SpellPower)!=0?"Spire":"Soldier";
    public BattlePiece(IBattleSurface ui,Node host,int card,int flags,bool leader) {
        skin=ui;
        Card=card;hero=leader;
        Root.Name=leader?$"Hero{card}":$"Piece{card}";host.AddChild(Root);
        frame=leader?$"Warden{card}":Setting(flags);
        figure=Foundry.Mount(Root,frame,Surface);
        if(hero) {
            warden=WardenMotion.Attach(figure,card,false);
            figure.Scale=Vector3.One*.395f;
        } else if(CarvingMotion.Available(card)) {
            var carving=Foundry.Mount(figure,$"Carving{card}",Surface);
            carving.Name=$"Sculpt{card}";
            joints=CarvingMotion.Attach(carving,card);
        } else {
            if(ui.Illustration(card) is {} art) {
                Surface.SetShaderParameter("portrait",true);
                Surface.SetShaderParameter("illustration",art);
                figure.AddChild(new MeshInstance3D {Mesh=Lens,MaterialOverride=Surface});
            } else {
                // A missing print gets its own data label instead of another card's character.
                figure.AddChild(new Label3D {Text=card.ToString(),Position=Vector3.Back*.24f,
                    FontSize=24,PixelSize=.009f,OutlineSize=6});
            }
        }
        Flags(flags);Play("Idle");
    }
    static ArrayMesh ConvexPortrait() {
        const int segments=40,rings=12;
        var geo=new SurfaceTool();geo.Begin(Mesh.PrimitiveType.Triangles);
        for(int ring=0;ring<=rings;ring++)for(int k=0;k<segments;k++) {
            float a=k*Mathf.Tau/segments,r=(float)ring/rings;
            float x=r*Mathf.Cos(a),y=r*Mathf.Sin(a);
            geo.SetUV(new Vector2(2.5f+.49f*x,.5f-.49f*y));
            geo.SetNormal(new Vector3(.46f*x,.43f*y,1).Normalized());
            geo.AddVertex(new Vector3(.525f*x,.586f*y,.12f+.132f*(1-r*r)));
            if(ring==0)continue;
            int left=ring*segments+k,right=ring*segments+(k+1)%segments;
            geo.AddIndex(left);geo.AddIndex(left-segments);geo.AddIndex(right);
            if(ring==1)continue;
            geo.AddIndex(right);geo.AddIndex(left-segments);geo.AddIndex(right-segments);
        }
        return geo.Commit();
    }
    public bool NeedsFrame(int flags)=>!hero && Setting(flags)!=frame;
    public void UpdateFlags(int mask,bool active)=>Flags(active?currentFlags|mask:currentFlags&~mask);
    public void Flags(int flags) {
        currentFlags=flags;
        joints?.Freeze((flags&(int)UnitFlag.Frozen)!=0);
        Surface.SetShaderParameter("ice",(flags&(int)UnitFlag.Frozen)!=0?1f:0f);
        Surface.SetShaderParameter("ink",(flags&(int)UnitFlag.Hidden)!=0?1f:0f);
    }
    public void Brace(bool held,Vector2 heading)=>joints?.Brace(held,heading);
    public Vector3 Socket(string name)=>Root.ToGlobal(name=="Cast"?new(.28f,.25f,.25f):new(0,0,.22f));
    public void Reset() {
        foreach(var uniform in new[]{"ash","flash","ice","ink"})Surface.SetShaderParameter(uniform,0f);
        Root.Transform=Transform3D.Identity;warden?.Rest();joints?.Rest();Play("Idle");
    }
    public void Play(string motion,float speed=1) {
        if(warden!=null){warden.Play(motion,speed);return;}
        if(joints!=null){joints.Play(motion,speed);return;}
        pose?.Kill();pose=null;
        if(motion=="Idle"){figure.Rotation=Vector3.Zero;return;}
        pose=figure.CreateTween().SetSpeedScale(speed).SetTrans(Tween.TransitionType.Sine).SetEase(Tween.EaseType.InOut);
        var tilt=motion switch {
            "Attack"=>new Vector3(-.38f,.22f,-.11f),"Hit"=>new(.2f,-.25f,.19f),
            "Block"=>new(.13f,.3f,0),"Cast"=>new(.27f,-.18f,-.09f),
            "Spawn"=>new(0,.73f,.18f),"Death"=>new(-.8f,-.24f,.28f),_=>Vector3.Zero
        };
        if(motion=="Spawn")figure.Rotation=tilt;
        else pose.TweenProperty(figure,"rotation",tilt,motion=="Death"?.31:.105);
        if(motion!="Death")pose.TweenProperty(figure,"rotation",Vector3.Zero,.17);
    }
}
