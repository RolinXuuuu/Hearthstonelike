using Ember.Model;
using Ember.Presentation;
using Ember.Wire;
using Xunit;

public class CardPrintTests
{
    [Fact]
    public void RoomNumbersOverridePrintWithoutErasingTheEdition() {
        var book=Catalogue.BuiltIn.Cards.ToDictionary(c=>c.Id);
        var cards=new BattleCards(book);
        var reply=new Reply();
        foreach(var c in book.Values)reply.Faces.Add(new Face{Id=c.Id,Cost=c.Cost+1,Health=3,Name="新牌名"});
        cards.Accept(reply);
        foreach(var c in book.Values) {
            var face=cards[c.Id];
            Assert.Equal(c.Cost+1,face.Cost);
            Assert.Equal("新牌名",face.Name);
            Assert.Equal(3,face.Health);
            Assert.Equal(c.Rarity,face.Rarity);
            Assert.Equal(c.School,face.School);
            Assert.Equal(c.Races,face.Races);
        }
        cards.Reset();
        Assert.Same(book[9103],cards[9103]);
    }
}
