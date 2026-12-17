using Ember.Wire;
using Godot;

namespace Ember.Presentation;

internal sealed class Figurine
{
    public readonly Node3D Root;
    public readonly int Card;
    public readonly ShaderMaterial Surface;
    readonly AnimationPlayer animator;
    readonly Skeleton3D skeleton;
    int currentFlags;
    static string Family(int card)=>card switch {
        2=>"Luna",
        10005 or 10008 or 10028 or 10043=>"Beast",
        9001 or 10004 or 10014 or 10030 or 10034 or 10049 or 10050=>"Spirit",
        1 or 10002 or 10007 or 10010 or 10011 or 10025 or 10027 or 10032 or 10033 or 10044 or 10051=>"Titan",
        _=>"Mage" };
    public Figurine(Studio studio,Node host,int card) {
        Card=card;
        Root=studio.Model(host,$"Characters/{card}",out Surface);
        animator=(AnimationPlayer)Root.FindChildren("*","AnimationPlayer",true,false).First();
        skeleton=(Skeleton3D)Root.FindChildren("*","Skeleton3D",true,false).First();
        studio.ShareMotions(animator,Family(card));
        Play("Idle");
        animator.Seek((card%13)/9.0,true);
    }
    public void Play(string motion,float speed=1) {
        if(!animator.HasAnimation(motion))return;
        animator.ClearQueue();
        animator.Play(motion,.036,speed);
        if(motion!="Idle" && motion!="Death")animator.Queue("Idle");
    }
    public Vector3 Socket(string name) {
        int i=skeleton.FindBone(name);
        return i<0?Root.Position:skeleton.ToGlobal(skeleton.GetBoneGlobalPose(i).Origin);
    }
    public void UpdateFlags(int mask,bool active)=>Flags(active?currentFlags|mask:currentFlags&~mask);
    public void Flags(int flags) {
        currentFlags=flags;
        Surface.SetShaderParameter("ice",(flags&(int)UnitFlag.Frozen)!=0?1f:0f);
        Surface.SetShaderParameter("ink",(flags&(int)UnitFlag.Hidden)!=0?1f:0f);
    }
    public void Reset() {
        foreach(var p in new[]{"ash","ice","flash","ink"})Surface.SetShaderParameter(p,0f);
        Root.Transform=Transform3D.Identity;
        Play("Idle");
    }
}
