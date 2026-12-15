using Ember.Model;
using Ember.Presentation;
using Xunit;

public class PresentationProfilesTests
{
    [Fact]
    public void LibraryBindsCardsAndDistinctPowers() {
        var data=Catalogue.BuiltIn;
        var fx=CardProfiles.BuiltIn;
        Assert.Equal(673,data.Roster.Rules.Count);
        Assert.All(data.Cards,c=>Assert.True(fx.ContainsKey(c.Id),c.Name));
        Assert.Equal(11,data.Classes.Select(h=>fx[h.Power.Id]).Distinct().Count());
        Assert.Equal(Motif.Heal,fx[9105].Style);
        Assert.Equal(Motif.Fire,fx[1069501].Style);
        Assert.Equal(Motif.Frost,fx[1111365].Style);
        Assert.Equal(Delivery.Rain,fx[1069502].Path);
        Assert.Equal(Delivery.Wave,fx[1069519].Path);
        Assert.True(fx[1001087].Power>fx[1069501].Power);
        Assert.False(fx.ContainsKey(-1));
    }
}
