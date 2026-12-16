using Ember.Wire;
namespace Ember.Presentation;

public sealed class Timeline
{
    readonly Queue<View> frames = new();
    public View? Shown {get; private set;}
    public bool Waiting => frames.Count!=0;
    public int Pending=>frames.Count;
    public void Reset() { frames.Clear(); Shown=null; }
    public bool Accept(Reply reply)
    {
        bool reset=reply.Token!="" || reply.Error!="" || frames.Count>=8;
        if(reset)Reset();
        if (reply.View!=null) frames.Enqueue(reply.View);
        return reset;
    }
    public View? Next(bool playing, bool skip)
    {
        if(frames.Count==0 || (!skip && playing)) return null;
        if(skip) while(frames.Count>1) frames.Dequeue();
        Shown=frames.Dequeue();
        return Shown;
    }
}
