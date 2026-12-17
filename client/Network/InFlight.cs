using Ember.Wire;

namespace Ember.Network;

// A broadcast can arrive before the response to our own request.
public sealed class InFlight
{
    public Request? Pending { get; private set; }
    public void Sent(Request? packet) => Pending=packet;

    public Command? Accept(Reply reply)
    {
        if(Pending is not {} sent) return null;
        if(reply.Token!="" || reply.Ack>=sent.Seq || reply.View?.Phase is ViewPhase.Settling or ViewPhase.Over) {
            Pending=null;
            return null;
        }
        if(reply.Error=="") return null;
        Pending=null;
        // Only a simultaneous mulligan can safely be replayed on a newer board.
        if(reply.Error=="STALE" && sent.Command.Kind==Kind.Keep &&
           reply.View is {Phase:ViewPhase.Mulligan} v && v.Version==sent.Version+1 &&
           reply.Ack+1==sent.Seq && v.Legal.Contains(sent.Command)) return sent.Command;
        return null;
    }
}
