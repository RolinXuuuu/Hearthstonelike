using Ember.Model;
using Xunit;

public class CardQueryTests
{
    [Fact]
    public void CatalogueFiltersNeverReturnTokensAndSeparateDrafts() {
        var cards=Catalogue.BuiltIn.Cards;
        var all=cards.Where(new CardQuery().Matches).ToList();
        Assert.Equal(673,all.Count);
        Assert.Equal(all.Count,all.Count(new CardQuery(Live:true).Matches)+all.Count(new CardQuery(Live:false).Matches));
        Assert.Equal(all.Where(c=>c.Cost>=7),cards.Where(new CardQuery(Cost:7).Matches));
        Assert.NotEmpty(all.Where(new CardQuery(Kind:"secret").Matches));
        Assert.All(all.Where(new CardQuery(Kind:"secret").Matches),c=>Assert.True(new CardQuery(Kind:"spell").Matches(c)));
        foreach(var c in all) {
            var q=new CardQuery(c.ClassIds[0],Math.Min(c.Cost,7),c.Name,c.Kind,c.Rarity,c.Races.FirstOrDefault()??"",c.School,c.Implemented);
            Assert.True(q.Matches(c));
            Assert.True((q with{Text=c.Text}).Matches(c));
            Assert.False((q with{Live=!c.Implemented}).Matches(c));
            Assert.False((q with{Group=99}).Matches(c));
        }
    }
}
