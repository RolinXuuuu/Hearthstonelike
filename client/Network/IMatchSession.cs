using Ember.Model;
using Ember.Wire;

namespace Ember.Network;

internal interface IMatchSession
{
    bool Busy { get; }
    View? Latest { get; }
    event Action<Reply>? Received;
    event Action<string>? Status;
    void Start(string url,Op mode,Deck deck,string code,string ticket);
    void Submit(Command command);
    void Tick();
    void Reset();
}
