using Ember.Model;
using Xunit;

public class CardIndexTests
{
    static readonly Catalogue Data = Catalogue.BuiltIn;
    static readonly CardIndex Index = Data.Index;

    [Fact]
    public void SourcesAndNonCollectibleOutputsStayDistinct()
    {
        Assert.Equal(289, Data.Cards.Count(c => c.Pack == "core"));
        Assert.Equal(384, Data.Cards.Count(c => c.Pack == "legacy"));
        foreach (var c in Data.Cards)
        {
            Assert.Equal(c.Limit > 0, Data.Roster.Rules.ContainsKey(c.Id));
            if (c.Limit == 0 && c.Kind != "power" && c.Id is not (9008 or 9219))
                Assert.Contains(Index.Links(c.Id), l => l.Kind == "source");
            foreach (var output in c.Links)
                Assert.Contains(new CardLink(c.Id, "source"), Index.Links(output.Card));
        }
        Assert.Empty(Index.Links(9008));
        Assert.Equal(9002, Assert.Single(Index.Links(9106)).Card);
        Assert.Equal("equip", Assert.Single(Index.Links(9106)).Kind);
        Assert.Equal(new[] {9003, 9004, 9005, 9006}, Index.Links(9107).Select(x => x.Card));
        Assert.Equal(new[] {9226, 9227, 9228}, Index.Links(1116713).Select(x => x.Card));
        Assert.Equal(new[] {9229, 9230}, Index.Links(1117028).Select(x => x.Card));
        Assert.Equal(new[] {9231, 9232}, Index.Links(1117037).Select(x => x.Card));
        Assert.Equal(new[] {9239, 9240}, Index.Links(1000570).Select(x => x.Card));
        Assert.All(Index.Links(1000570), l => Assert.Equal("transform", l.Kind));
        Assert.Contains(new CardLink(1069501, "gain"), Index.Links(1120426));
        Assert.Contains(new CardLink(9255, "legacy"), Index.Links(1111369));
    }

    [Fact]
    public void ReturningToLivePrintDoesNotRetainAnUnboundedHistory()
    {
        var altered = Index.Find(1000363)! with { Cost = 2, Attack = 13, Health = 4 };
        var path = new CardTrail(Index, altered);
        Assert.False(path.Back());
        Assert.False(path.Follow(9008));
        Assert.False(path.Follow(-1));
        for (int i = 0; i < 20; ++i)
        {
            Assert.True(path.Follow(9206));
            Assert.Same(Index.Find(9206), path.Current);
            Assert.True(path.Follow(1000559));
            Assert.True(path.Back());
            Assert.True(path.Follow(altered.Id));
            Assert.False(path.CanReturn);
            Assert.Same(altered, path.Current);
            Assert.NotSame(altered, path.Original);
        }
    }

    [Fact]
    public void RuleWrappingRetainsEveryGlyphAndKeepsStatPairsIntact()
    {
        static float Measure(string line)=>line.Sum(c=>char.IsAscii(c)?.58f:1f);
        foreach(var card in Data.Cards)
        foreach(float width in new[]{9f,12f,17f}) {
            string wrapped=CardTypography.Wrap(card.Text,width,Measure);
            Assert.Equal(card.Text.Replace("\n",""),wrapped.Replace("\n",""));
            Assert.DoesNotMatch(@"\n[，：；。、！？/]|[+/]\n|\d\n\d",wrapped);
            Assert.All(wrapped.Split('\n'),line=>Assert.True(Measure(line)<=width,$"{card.Id}: {line}"));
        }
    }

    [Fact]
    public void RejectsDuplicateUnknownOrUnimplementedTargets()
    {
        var card = Index.Find(1000077)!;
        var sheep = Index.Find(9201)!;
        Assert.Throws<InvalidDataException>(() => new CardIndex([card]));
        Assert.Throws<InvalidDataException>(() => new CardIndex([card, sheep with { Implemented = false }]));
        Assert.Throws<InvalidDataException>(() => new CardIndex([card with { Links = [..card.Links, ..card.Links] }, sheep]));
    }
}
