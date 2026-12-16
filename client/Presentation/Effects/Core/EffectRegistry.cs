namespace Ember.Presentation;

// Presets describe presentation, never damage or target selection.
public sealed class EffectRegistry
{
    readonly Dictionary<int,Preset> cards=[];
    readonly Dictionary<(string type,int card),Preset> events=[];
    static readonly Preset Neutral=new(Motif.Light,"ffd897");
    public void BindCard(int card,Preset preset)=>cards[card]=preset;
    public void BindEvent(string key,Preset preset,params int[] ids) {
        if(ids.Length==0)events[(key,0)]=preset;
        foreach(var id in ids)events[(key,id)]=preset;
    }
    public Preset Find(string type,int card=0) {
        if(events.TryGetValue((type,card),out var exact))return exact;
        if(type!="death" && cards.TryGetValue(card,out var spell))return spell;
        return events.GetValueOrDefault((type,0),Neutral);
    }
    public bool Bound(int card)=>cards.ContainsKey(card);
    public EffectRegistry() {
        var fire=new Preset(Motif.Fire,"ff6728",Delivery.Bolt,1,.36f);
        var ice=new Preset(Motif.Frost,"74eaff",Delivery.Bolt,1,.31f);
        var wave=new Preset(Motif.Tide,"3de6ec",Delivery.Wave,1,.32f);
        var heal=new Preset(Motif.Heal,"71ffac",Delivery.Aura,1,.25f);
        var ward=new Preset(Motif.Ward,"ffe495",Delivery.Aura);
        var gate=new Preset(Motif.Portal,"bf9cff",Delivery.Aura);
        var stars=new Preset(Motif.Stars,"f4d583",Delivery.Rain,1,.39f);
        var rune=new Preset(Motif.Rune,"e4a4ff",Delivery.Aura);
        BindEvent("attack",new(Motif.Strike,"ffebad"));
        BindEvent("block",new(Motif.Shatter,"8cecff"));
        BindEvent("heal",heal);BindEvent("summon",gate);BindEvent("transform",gate);
        BindEvent("death",new(Motif.Ash,"ffab56"));BindEvent("burn",fire);
        BindEvent("death",new(Motif.Ember,"ff8d35"),9001,10025,10026,10027,10028,10029,10030,10031,10032,10033,10034);
        BindEvent("death",new(Motif.Shatter,"69e0ff"),10043,10044,10045,10046,10047,10048,10049,10050,10051,10052);
        BindEvent("secret",rune);BindEvent("reveal",stars);BindEvent("status_add",ward);
        BindEvent("draw",wave);BindEvent("turn",ward);BindEvent("cast",rune);
        void Bind(Preset p,params int[] ids) {foreach(int id in ids)BindCard(id,p);}
        Bind(heal,10003,10014,10016,10020,10052,9102);
        Bind(ward,10002,10004,10007,10010,10011,10025,10034,10044,10047,10051,10055);
        Bind(rune,10001,10012,10024,10029,10032,10035,10038);
        Bind(gate,9001,10019,10022,10030,10057);
        Bind(wave,10006,10008,10013,10018,10023,10043,10045,10048,10050,10054,10056,10058);
        Bind(new(Motif.Mist,"c399ff",Delivery.Aura),10005,10017,10049);
        Bind(new(Motif.Light,"ffe9b3",Delivery.Bolt,1,.28f),10009,10015,10021);
        Bind(new(Motif.Ember,"ffb143",Delivery.Aura),10026);
        Bind(fire,10027,10028,10033,10036,10040,10041);
        Bind(fire with {Power=.73f,Flight=.28f},9101);
        Bind(fire with {Power=1.68f,Flight=.47f},10042);
        Bind(fire with {Path=Delivery.Wave},10031,10037);
        Bind(stars with {Color="ff7931",Power=1.55f,Flight=.5f},10039);
        Bind(ice,10046,10053,10059);
        Bind(wave with {Style=Motif.Frost,Power=1.47f,Flight=.42f},10060);
        BindEvent("armor",ward);
        BindEvent("equip",new(Motif.Strike,"fff5cd",Delivery.Touch,1.15f));
        foreach(var (id,profile) in CardProfiles.BuiltIn) BindCard(id,profile);
    }
}
