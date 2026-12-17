using Ember.Wire;

namespace Ember.Presentation;

// Presets describe presentation, never damage or target selection.
public sealed class EffectRegistry
{
    readonly Dictionary<int,Preset> cards=[];
    readonly Dictionary<(EventType type,int card),Preset> events=[];
    static readonly Preset Neutral=new(Motif.Light,"ffd897");
    public void BindCard(int card,Preset preset)=>cards[card]=preset;
    public void BindEvent(EventType key,Preset preset,params int[] ids) {
        if(ids.Length==0)events[(key,0)]=preset;
        foreach(var id in ids)events[(key,id)]=preset;
    }
    public Preset Find(EventType type,int card=0) {
        if(events.TryGetValue((type,card),out var exact))return exact;
        if(type!=EventType.Death && cards.TryGetValue(card,out var spell))return spell;
        return events.GetValueOrDefault((type,0),Neutral);
    }
    public bool Bound(int card)=>cards.ContainsKey(card);
    public EffectRegistry() {
        var fire=new Preset(Motif.Fire,"ff6728",Delivery.Bolt,1,.36f);
        var wave=new Preset(Motif.Tide,"3de6ec",Delivery.Wave,1,.32f);
        var heal=new Preset(Motif.Heal,"71ffac",Delivery.Aura,1,.25f);
        var ward=new Preset(Motif.Ward,"ffe495",Delivery.Aura);
        var gate=new Preset(Motif.Portal,"bf9cff",Delivery.Aura);
        var stars=new Preset(Motif.Stars,"f4d583",Delivery.Rain,1,.39f);
        var rune=new Preset(Motif.Rune,"e4a4ff",Delivery.Aura);
        BindEvent(EventType.Attack,new(Motif.Strike,"ffebad"));
        BindEvent(EventType.Block,new(Motif.Shatter,"8cecff"));
        BindEvent(EventType.Heal,heal);BindEvent(EventType.Summon,gate);BindEvent(EventType.Transform,gate);
        BindEvent(EventType.Death,new(Motif.Ash,"ffab56"));BindEvent(EventType.Burn,fire);
        BindEvent(EventType.Secret,rune);BindEvent(EventType.Reveal,stars);BindEvent(EventType.StatusAdd,ward);
        BindEvent(EventType.Draw,wave);BindEvent(EventType.Turn,ward);BindEvent(EventType.Cast,rune);
        BindEvent(EventType.Armor,ward);
        BindEvent(EventType.Equip,new(Motif.Strike,"fff5cd",Delivery.Touch,1.15f));
        foreach(var (id,profile) in CardProfiles.BuiltIn) BindCard(id,profile);
    }
}
