using Ember.Wire;
namespace Ember.Presentation;

public enum Beat { Launch, Impact, Depart, Arrive, Change, Draw, Reveal, Turn }
public record Cue(double At,Beat Beat,Event Event,Preset Fx,int Origin,int Target);

// Compile public events once. Batch peers are parallel, later causes wait for the
// preceding impact, and lethal cohorts vacate their slots before a death skill.
public sealed class EffectSequence
{
    public IReadOnlyList<Cue> Cues { get; }
    public double Duration { get; }
    public EffectSequence(View view,EffectRegistry fx) {
        var cues=new List<Cue>();
        double cursor=0,finish=0,impact=0;
        (int cause,int batch)? group=null;
        int? inFlight=null;
        var casts=new Dictionary<int,(Preset fx,int origin)>();
        var events=ImpactEvents.Visible(view.Events).ToList();
        for(int i=0;i<events.Count;i++) {
            var e=events[i];
            int card=e.CauseCardId;
            int source=e.OriginId!=0?e.OriginId:e.Source;
            // One landing per resolution batch. A child cast can interrupt its
            // parent; later batches inherit the parent's effect, not its time.
            double Land() {
                if(group!=(e.CauseId,e.BatchId)) {
                    if(inFlight!=e.CauseId)impact=cursor;
                    inFlight=null;
                    group=(e.CauseId,e.BatchId);
                }
                return impact;
            }
            void Add(double at,Beat beat,Preset preset,int from,int to,double hold=0) {
                cues.Add(new(at,beat,e,preset,from,to));
                finish=Math.Max(finish,at+hold);
            }
            switch(e.Type) {
                case EventType.Play when events.Any(x=>x.Type is EventType.Cast or EventType.Summon && x.Value==e.Value):
                    break;
                case EventType.Play:case EventType.Cast:case EventType.Attack: {
                    bool attacking=e.Type==EventType.Attack;
                    var current=attacking?fx.Find(EventType.Attack):fx.Find(e.Type,card!=0?card:e.Value);
                    casts[e.CauseId]=(current,source);
                    group=null;inFlight=e.CauseId;
                    var target=e.Target;
                    if(target==0 && !attacking)target=events.Skip(i+1).TakeWhile(x=>x.CauseId==e.CauseId)
                        .FirstOrDefault(x=>x.Target!=0)?.Target??source;
                    impact=cursor+(attacking?.23:current.Flight);
                    Add(cursor,Beat.Launch,current,source,target,attacking?.50:current.Flight+.12);
                    cursor=impact+.04;
                    break;
                }
                case EventType.Armor:case EventType.Damage:case EventType.Heal:case EventType.Block:case EventType.PowerDelta:case EventType.LifeDelta:
                case EventType.StatusAdd:case EventType.StatusRemove:case EventType.Aura: {
                    bool related=casts.TryGetValue(e.CauseId,out var cast);
                    var preset=e.Type is EventType.Armor or EventType.Block or EventType.Heal?fx.Find(e.Type):related?cast.fx:fx.Find(e.Type,card);
                    double at=Land();
                    Add(at,Beat.Impact,preset,related?cast.origin:source,e.Target,.12);
                    cursor=Math.Max(cursor,at+.055);
                    break;
                }
                case EventType.Death: {
                    double at=Land()+.045;
                    Add(at,Beat.Depart,fx.Find(EventType.Death,e.Value),e.Source,e.Source,.31);
                    cursor=Math.Max(cursor,at+.30);
                    break;
                }
                case EventType.Summon:case EventType.Transform: {
                    double at=Land();
                    var visual=fx.Find(e.Type,card==e.Value?0:card);
                    Add(at,e.Type==EventType.Summon?Beat.Arrive:Beat.Change,visual,source,e.Target,.23);
                    cursor=Math.Max(cursor,at+.126);
                    break;
                }
                case EventType.Draw:case EventType.Burn:
                    Add(cursor,Beat.Draw,fx.Find(e.Type),e.Source,0,.22);cursor+=.052;break;
                case EventType.Secret:case EventType.Reveal:
                    Add(cursor,Beat.Reveal,fx.Find(e.Type),e.Source,e.Target,.16);cursor+=.14;break;
                case EventType.Turn:Add(cursor,Beat.Turn,fx.Find(e.Type),source,source);break;
                // The next projected board, hand or journal already shows these
                // changes. A second animation would invent another action.
                case EventType.Counter:case EventType.Activate:case EventType.Trade:
                case EventType.Build:case EventType.Awaken:case EventType.Control:
                case EventType.Return:case EventType.Collapse:case EventType.Equip:
                case EventType.Unequip:case EventType.Hero:case EventType.NewPower:
                case EventType.LifeCost:case EventType.HandBuff:case EventType.Corpses:
                case EventType.Discard:case EventType.Copy:case EventType.Generate:
                    break;
                default:throw new InvalidDataException($"Unsupported public event: {e.Type}");
            }
        }
        Cues=cues.OrderBy(x=>x.At).ToList();Duration=finish;
    }
}
