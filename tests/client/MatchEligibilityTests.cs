using Ember.Model;
using Ember.Precheck;
using Ember.Wire;
using Xunit;

public class MatchEligibilityTests
{
    [Fact]
    public void EveryCollectibleCanEnterAllModesInALegalDeck() {
        var data=Catalogue.BuiltIn;
        var book=new DeckBook(data,data.Defaults());
        var neutral=data.Cards.Where(new CardQuery(Group:0).Matches).Select(c=>c.Id).ToArray();
        foreach(var card in data.Cards.Where(new CardQuery().Matches)) {
            var draft=new Deck("测试",card.Faction==0?1:card.Faction,[..neutral.Where(id=>id!=card.Id).Take(29)]);
            Assert.True(draft.Add(card,book),card.Name);
            book.SaveLocal(book.Current,draft,_=>{});
            foreach(var op in new[]{Op.Bot,Op.Create,Op.Join})
                Assert.Null(LobbyChecks.EntryError(book,op,"123456"));
        }
    }
}
