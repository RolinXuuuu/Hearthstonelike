using Ember.Model;
using Ember.Wire;

namespace Ember.Network;

// Scope all acceptance checks to a single admission, including a waiting host
// who has a room but no match yet. Never merge two catalogues or two seats.
public sealed class MatchFeed(Catalogue catalogue)
{
    string room="",match="",content="";
    int version=-1,side=-1;
    ulong ack;
    Settlement last;

    public bool Accept(Reply message,bool account) {
        if(message.Error!="" && message.View==null)return true;
        if(message.RosterVersion!=catalogue.RosterVersion || message.CatalogueVersion!=catalogue.CatalogueVersion ||
           message.Room=="" || message.Content=="" || message.Ack<ack)return false;
        if(room=="" && message.Token=="")return false;
        if(room!="" && (message.Room!=room || message.Content!=content))return false;
        if(match!="" && message.MatchId!=match)return false;
        if(message.Token!="") {
            var seen=new HashSet<int>();
            if(message.Faces.Count!=catalogue.Cards.Count)return false;
            foreach(var face in message.Faces)
                if(!seen.Add(face.Id) || catalogue.Index.Find(face.Id)==null)return false;
        } else if(message.Faces.Count!=0)return false;
        if(message.View is {} view) {
            if(message.MatchId=="" || view.Version<version || view.Players.Count!=2 ||
               view.Side is <0 or >1 || (side>=0 && side!=view.Side))return false;
            var opponent=view.Players[1-view.Side];
            if(view.Phase==ViewPhase.Unknown || !Enum.IsDefined(view.Phase) ||
               opponent.Hand.Count!=0 || opponent.Secrets.Count!=0 ||
               view.Events.Any(e=>e.Type==EventType.Unknown || !Enum.IsDefined(e.Type)))return false;
            if((view.Phase is ViewPhase.Discover or ViewPhase.Target or ViewPhase.Option) &&
               (view.Actor!=view.Side || view.Skill==0 || view.Legal.Count==0 ||
                view.Legal.Any(c=>c.Kind!=Kind.Choose)))return false;
            var expected=view.Phase switch {
                ViewPhase.Over when account=>Settlement.Stored,
                ViewPhase.Settling when account=>Settlement.Pending,
                _=>Settlement.NoneDue
            };
            if(message.Settlement!=expected || expected<last || (last!=Settlement.NoneDue && view.Version!=version) ||
               (view.Phase==ViewPhase.Settling && (!account || view.Winner!=-1 || view.Legal.Count!=0)))return false;
            side=view.Side;
            version=view.Version;
        } else if(version>=0 || message.MatchId!="" || message.Settlement!=Settlement.NoneDue)return false;
        room=message.Room;
        match=message.MatchId;
        content=message.Content;
        ack=message.Ack;
        last=message.Settlement;
        return true;
    }
}
