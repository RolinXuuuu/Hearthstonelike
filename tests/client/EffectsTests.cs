using Ember.Model;
using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class EffectsTests
{
    readonly EffectRegistry fx=new();
    [Fact] public void FullCatalogueAndReuse() {
        var book=Catalogue.Parse(File.ReadAllText(Path.Combine(AppContext.BaseDirectory,"cards.json")));
        Assert.All(book.Cards,c=>Assert.True(fx.Bound(c.Id),c.Name));
        Assert.Same(fx.Find("cast",10046),fx.Find("cast",10053));
        Assert.True(fx.Find("cast",10036).Power<fx.Find("cast",10042).Power);
        Assert.Equal(fx.Find("heal"),fx.Find("heal",80000));
    }
    [Fact] public void ShieldDeathSpawnOrdering() {
        var frame=new View { Events={
            new Event{Type="attack",Source=3,Target=4,CauseId=1,BatchId=1},
            new Event{Type="block",Target=4,CauseId=1,BatchId=1},
            new Event{Type="damage",Target=3,Value=2,CauseId=1,BatchId=1},
            new Event{Type="death",Source=3,Value=10026,CauseId=1,BatchId=1},
            new Event{Type="cast",Source=3,CauseCardId=10026,CauseId=2},
            new Event{Type="summon",OriginId=3,Source=1,Target=5,Value=9001,CauseCardId=10026,CauseId=2}}};
        var plan=new EffectSequence(frame,fx);
        Assert.Equal(.23,plan.Cues[1].At,3);Assert.Equal(plan.Cues[1].At,plan.Cues[2].At);
        Assert.True(plan.Cues[3].At<plan.Cues[4].At);
        Assert.Equal(Beat.Arrive,plan.Cues[^1].Beat);Assert.Equal(3,plan.Cues[^1].Origin);
        Assert.InRange(plan.Duration,.7,1.2);
    }
    [Fact] public void AreaSpellHasOneLaunchAndSimultaneousDeaths() {
        var v=new View{Events={new Event{Type="play",Value=10039},new Event{Type="cast",CauseId=1,Value=10039}}};
        foreach(int id in new[]{3,4,5})v.Events.Add(new Event{Type="damage",Target=id,CauseId=1,BatchId=2});
        foreach(int id in new[]{3,4})v.Events.Add(new Event{Type="death",Source=id,CauseId=1,BatchId=2});
        var cues=new EffectSequence(v,fx).Cues;
        Assert.Single(cues,x=>x.Beat==Beat.Launch);
        Assert.Single(cues.Where(x=>x.Beat==Beat.Impact).Select(x=>x.At).Distinct());
        Assert.Single(cues.Where(x=>x.Beat==Beat.Depart).Select(x=>x.At).Distinct());
        Assert.Equal(Delivery.Rain,cues[0].Fx.Path);
    }
    [Fact] public void ChildTriggerDoesNotStealParentBatchOrColour() {
        var v=new View{Events={
            new Event{Type="cast",Source=1,Value=10036,CauseId=1,BatchId=1},
            new Event{Type="damage",Target=4,CauseId=1,BatchId=2},
            new Event{Type="death",Source=4,Value=10043,CauseId=1,BatchId=2},
            new Event{Type="cast",Source=4,Value=10043,CauseId=3,BatchId=3},
            new Event{Type="draw",Source=2,CauseId=3,BatchId=4},
            new Event{Type="damage",Target=5,CauseId=1,BatchId=5},
            new Event{Type="block",Target=6,CauseId=1,BatchId=5},
            new Event{Type="damage",Target=5,CauseId=1,BatchId=6}}};
        var cues=new EffectSequence(v,fx).Cues;
        Assert.Equal(Motif.Shatter,cues[2].Fx.Style);
        Assert.True(cues[2].At+.29<cues[3].At);
        Assert.True(cues[4].At<cues[5].At);
        Assert.Equal(1,cues[5].Origin);
        Assert.Equal(Motif.Fire,cues[5].Fx.Style);
        Assert.Equal(cues[5].At,cues[6].At);
        Assert.True(cues[5].At<cues[7].At);
    }
    [Fact] public void DeathCanBeReboundIndependentlyOfTheCardSkill() {
        var skill=fx.Find("cast",10026);
        fx.BindEvent("death",new(Motif.Mist,"ccbb99"),10026);
        Assert.Equal(Motif.Mist,fx.Find("death",10026).Style);
        Assert.Same(skill,fx.Find("cast",10026));
        Assert.Equal(Motif.Ash,fx.Find("death",80800).Style);
    }
}
