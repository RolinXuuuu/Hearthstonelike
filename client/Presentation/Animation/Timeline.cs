using Ember.Wire;
namespace Ember.Presentation;

public sealed class Timeline
{
    readonly Queue<View> frames = new();
    public View? Shown {get; private set;}
    public bool Waiting => frames.Count!=0;
    double left;
    public void Reset() { frames.Clear(); Shown=null; left=0; }
    public void Accept(Reply reply)
    {
        if (reply.Token!="" || reply.Error!="" || frames.Count>8) Reset();
        if (reply.View!=null) frames.Enqueue(reply.View);
    }
    public View? Next(double dt, bool skip)
    {
        left-=dt;
        if(frames.Count==0 || (!skip && left>0)) return null;
        if(skip) while(frames.Count>1) frames.Dequeue();
        Shown=frames.Dequeue();
        left=Shown.Events.Count==0?0:Math.Min(.6,.16+Shown.Events.Count*.058);
        return Shown;
    }
}
