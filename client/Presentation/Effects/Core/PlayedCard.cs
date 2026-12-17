using Ember.Wire;

namespace Ember.Presentation;

public sealed record PlayedCard(int Card,int Index,int Instance,bool Local,bool Concealed)
{
    public static PlayedCard? Find(View before,View next,int submitted) {
        if(next.Version!=before.Version+1 || next.Side!=before.Side)return null;
        var e=next.Events.FirstOrDefault(x=>x.Type is EventType.Play or EventType.Counter or EventType.Secret);
        if(e==null || e.Source is not (1 or 2))return null;
        bool secret=e.Type==EventType.Secret;
        // An enemy secret has no printable identity, even in a debug view.
        if(e.Source!=next.Side+1)return new(secret?0:e.Value,-1,0,false,secret);
        var old=before.Players[before.Side].Hand;
        var current=next.Players[next.Side].Hand;
        PlayedCard? result=null;
        for(int i=0;i<old.Count;i++) {
            var slot=old[i];
            if(!secret && e.Value!=slot.Card || current.Any(x=>x.Instance==slot.Instance))continue;
            var found=new PlayedCard(slot.Card,i,slot.Instance,true,false);
            if(slot.Instance==submitted)return found;
            result??=found;
        }
        return result;
    }
}
