using Ember.Model;
using Ember.Precheck;
using Ember.Wire;
using Xunit;

public class MatchEligibilityTests
{
    [Fact]
    public void PendingEffectStaysInDraftButBlocksEveryMode() {
        var data=Catalogue.BuiltIn;
        var live=new DeckBook(data,data.Defaults());
        Assert.All(live.Decks,d=>Assert.True(d.Playable(live)));
        var card=live.Cards[live.Current.Cards[0]];
        var restricted=new Catalogue(data.Cards.Select(c=>c.Id==card.Id?c with {Implemented=false}:c).ToList(),data.Classes);
        var book=new DeckBook(restricted,restricted.Defaults());
        var draft=book.Current.Copy();
        book.SaveLocal(null,draft,_=>{});
        Assert.False(book.Current.Playable(book));
        foreach(var op in new[]{Op.Bot,Op.Create,Op.Join})
            Assert.Contains(card.Name,LobbyChecks.EntryError(book,op,"123456"));
    }
}
