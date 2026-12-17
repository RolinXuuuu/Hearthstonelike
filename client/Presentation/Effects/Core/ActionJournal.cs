using Ember.Wire;

namespace Ember.Presentation;

// Store only public identities, resolved before deaths, transformations or control changes.
public sealed record JournalEntry(int Turn,int Side,EventType Kind,int Card,int Hero,int TargetCard,int TargetHero)
{
    public int Version {get;init;}
}

public sealed class ActionJournal
{
    public const int Capacity=32;
    readonly List<JournalEntry> entries=[];
    public IReadOnlyList<JournalEntry> Entries=>entries;
    public JournalEntry[] VisibleAt(int version)=>entries.Where(e=>e.Version<=version).ToArray();
    View? previous;
    public void Clear(){previous=null;entries.Clear();}

    public void Accept(View view) {
        if(view.Players.Count!=2 || view.Side is not (0 or 1))return;
        if(previous!=null && previous.Side!=view.Side)Clear();
        if(previous!=null && view.Version<=previous.Version)return;
        var before=previous?.Version==view.Version-1?previous:view;
        previous=view;
        (int owner,int card,int hero) Entity(int id) {
            if(id<=0)return (-1,0,0);
            if(id<=2)return (id-1,0,before.Players[id-1].Faction);
            for(int i=0;i<2;i++)
                foreach(var u in before.Players[i].Board)if(u.Id==id)return (i,u.Card,0);
            if(before!=view)for(int i=0;i<2;i++)
                foreach(var u in view.Players[i].Board)if(u.Id==id)return (i,u.Card,0);
            return (-1,0,0);
        }
        bool power=false;
        void Append(EventType kind,int side,int card,int hero,int target) {
            if(side<0 || (card==0 && hero==0 && kind!=EventType.Secret))return;
            var victim=Entity(target);
            entries.Insert(0,new(view.Turn,side,kind,card,hero,victim.card,victim.hero){Version=view.Version});
            if(entries.Count>Capacity)entries.RemoveAt(Capacity);
        }
        foreach(var e in view.Events) {
            switch(e.Type) {
                case EventType.Play:case EventType.Counter:case EventType.Reveal:case EventType.Activate:
                    Append(e.Type,Entity(e.Source).owner,e.Value,0,e.Target);break;
                case EventType.Secret:
                    // Never consult the hand, secrets, event value or target for a hidden play.
                    Append(e.Type,Entity(e.Source).owner,0,0,0);break;
                case EventType.Attack:
                    var source=Entity(e.Source);
                    Append(e.Type,source.owner,source.card,source.hero,e.Target);break;
                case EventType.Cast when !power && e.Source is 1 or 2 && e.Value!=0 && e.Value==before.Players[e.Source-1].PowerId:
                    Append(EventType.Cast,e.Source-1,e.Value,0,e.Target);power=true;break;
            }
        }
        if(!power && before!=view && before.Actor is 0 or 1) {
            var old=before.Players[before.Actor];var current=view.Players[before.Actor];
            if(!old.PowerUsed && current.PowerUsed && old.PowerId==current.PowerId)
                Append(EventType.Cast,before.Actor,current.PowerId,0,0);
        }
    }
}
