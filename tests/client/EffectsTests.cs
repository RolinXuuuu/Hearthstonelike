using Ember.Model;
using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class EffectsTests
{
    readonly EffectRegistry fx=new();
    [Fact] public void AllWireEventsHaveAPresentationPolicy() {
        foreach(var type in Enum.GetValues<EventType>().Where(t=>t!=EventType.Unknown)) {
            var frame=new View{Events={new Event{Type=type,Source=1,Target=2,Value=1}}};
            var before=frame.Clone();
            _=new EffectSequence(frame,fx);
            Assert.Equal(before,frame);
        }
        Assert.Throws<InvalidDataException>(()=>new EffectSequence(new View{Events={new Event()}},fx));
    }
    [Fact] public void FullCatalogueAndReuse() {
        var book=Catalogue.Parse(File.ReadAllText(Path.Combine(AppContext.BaseDirectory,"cards.json")));
        Assert.All(book.Cards,c=>Assert.True(fx.Bound(c.Id),c.Name));
        Assert.Same(fx.Find(EventType.Cast,1052255),fx.Find(EventType.Cast,1111365));
        Assert.True(fx.Find(EventType.Cast,1069501).Power<fx.Find(EventType.Cast,1001087).Power);
        Assert.Equal(fx.Find(EventType.Heal),fx.Find(EventType.Heal,80000));
    }
    [Fact] public void ShieldDeathSpawnOrdering() {
        var frame=new View { Events={
            new Event{Type=EventType.Attack,Source=3,Target=4,CauseId=1,BatchId=1},
            new Event{Type=EventType.Block,Target=4,CauseId=1,BatchId=1},
            new Event{Type=EventType.Damage,Target=3,Value=2,CauseId=1,BatchId=1},
            new Event{Type=EventType.Death,Source=3,Value=1000778,CauseId=1,BatchId=1},
            new Event{Type=EventType.Cast,Source=3,CauseCardId=1000778,CauseId=2},
            new Event{Type=EventType.Summon,OriginId=3,Source=1,Target=5,Value=9210,CauseCardId=1000778,CauseId=2}}};
        var plan=new EffectSequence(frame,fx);
        Assert.Equal(.23,plan.Cues[1].At,3);Assert.Equal(plan.Cues[1].At,plan.Cues[2].At);
        Assert.True(plan.Cues[3].At<plan.Cues[4].At);
        Assert.Equal(Beat.Arrive,plan.Cues[^1].Beat);Assert.Equal(3,plan.Cues[^1].Origin);
        Assert.InRange(plan.Duration,.7,1.2);
    }
    [Fact] public void AreaSpellHasOneLaunchAndSimultaneousDeaths() {
        var v=new View{Events={new Event{Type=EventType.Play,Value=1069502},new Event{Type=EventType.Cast,CauseId=1,Value=1069502}}};
        foreach(int id in new[]{3,4,5})v.Events.Add(new Event{Type=EventType.Damage,Target=id,CauseId=1,BatchId=2});
        foreach(int id in new[]{3,4})v.Events.Add(new Event{Type=EventType.Death,Source=id,CauseId=1,BatchId=2});
        var cues=new EffectSequence(v,fx).Cues;
        Assert.Single(cues,x=>x.Beat==Beat.Launch);
        Assert.Single(cues.Where(x=>x.Beat==Beat.Impact).Select(x=>x.At).Distinct());
        Assert.Single(cues.Where(x=>x.Beat==Beat.Depart).Select(x=>x.At).Distinct());
        Assert.Equal(Delivery.Rain,cues[0].Fx.Path);
    }
    [Fact] public void ChildTriggerDoesNotStealParentBatchOrColour() {
        fx.BindEvent(EventType.Death,new(Motif.Shatter,"69e0ff"),1102228);
        var v=new View{Events={
            new Event{Type=EventType.Cast,Source=1,Value=1069501,CauseId=1,BatchId=1},
            new Event{Type=EventType.Damage,Target=4,CauseId=1,BatchId=2},
            new Event{Type=EventType.Death,Source=4,Value=1102228,CauseId=1,BatchId=2},
            new Event{Type=EventType.Cast,Source=4,Value=1102228,CauseId=3,BatchId=3},
            new Event{Type=EventType.Draw,Source=2,CauseId=3,BatchId=4},
            new Event{Type=EventType.Damage,Target=5,CauseId=1,BatchId=5},
            new Event{Type=EventType.Block,Target=6,CauseId=1,BatchId=5},
            new Event{Type=EventType.Damage,Target=5,CauseId=1,BatchId=6}}};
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
        var skill=fx.Find(EventType.Cast,1000778);
        fx.BindEvent(EventType.Death,new(Motif.Mist,"ccbb99"),1000778);
        Assert.Equal(Motif.Mist,fx.Find(EventType.Death,1000778).Style);
        Assert.Same(skill,fx.Find(EventType.Cast,1000778));
        Assert.Equal(Motif.Ash,fx.Find(EventType.Death,80800).Style);
    }
}
