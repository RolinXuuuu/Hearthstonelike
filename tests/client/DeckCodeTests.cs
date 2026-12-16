using Ember.Model;
using Ember.Precheck;
using Xunit;

public class DeckCodeTests
{
    static DeckBook Books()=>new(Catalogue.BuiltIn,Catalogue.BuiltIn.Defaults());

    [Fact]
    public void PresetsAndIncompleteDecksKeepOrderButNeverIdentity() {
        var book=Books();
        foreach(var deck in book.Decks)
        foreach(int n in new[]{0,1,15,29,30}) {
            var source=deck with{Cards=[..deck.Cards.Take(n)],Id="private",Revision=32};
            string code=DeckCode.Encode(source);
            Assert.Null(DeckCode.Import(" \n"+code+"\r",book,out var copy));
            Assert.Equal(source.Cards,copy!.Cards);
            Assert.Equal(source.Faction,copy.Faction);
            Assert.Equal("",copy.Id);
            Assert.Equal(0,copy.Revision);
            Assert.Equal(code,DeckCode.Encode(copy));
            Assert.Equal(code,DeckCode.Encode(source with{Name="other",Id="new"}));
        }
    }

    [Fact]
    public void ConflictingRuneRequirementsBlockImport() {
        var source=Catalogue.BuiltIn;
        var frost=source.Cards.Single(c=>c.Id==1111321) with{Id=2000002,Runes=[0,3,0]};
        var variant=new Catalogue([..source.Cards,frost],source.Classes);
        var book=new DeckBook(variant,variant.Defaults());
        string code=DeckCode.Encode(new Deck("",11,[1111321,frost.Id]));
        Assert.Contains("符文组合冲突",DeckCode.Import(code,book,out var copy));
        Assert.Null(copy);
    }

    [Fact]
    public void FailuresNeverPublishAPartialDeck() {
        var book=Books();
        var deck=book.Current;
        string code=DeckCode.Encode(deck);
        void Reject(string value) {
            Assert.NotNull(DeckCode.Import(value,book,out var copy));
            Assert.Null(copy);
            Assert.Same(deck,book.Current);
        }
        foreach(var input in new[]{"",code[..^1],code+"!",code.Insert(5," "),new string('a',200),"HL2-"+code[4..],
            code[..8]+(code[8]=='A'?'B':'A')+code[9..]})Reject(input);
        foreach(int id in new[]{-1,0,9101,int.MaxValue}) Reject(DeckCode.Encode(deck with{Cards=[deck.Cards[0],id]}));
        Reject(DeckCode.Encode(deck with{Faction=230}));
        Reject(DeckCode.Encode(deck with{Cards=[book.Cards.Values.First(c=>c.Limit>0 && !deck.Allowed(c)).Id]}));
        int legend=book.Cards.Values.First(c=>c.Limit==1 && deck.Allowed(c)).Id;
        Reject(DeckCode.Encode(deck with{Cards=[legend,legend]}));
        Assert.Throws<ArgumentException>(()=>DeckCode.Encode(deck with{Cards=[..deck.Cards,legend]}));
        book.ApplyProfile(new("guest",0,[],[],[deck]));
        Reject(code);
    }
}
