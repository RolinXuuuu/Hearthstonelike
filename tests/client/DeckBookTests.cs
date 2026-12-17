using Ember.Model;
using Ember.Presentation;
using Ember.Precheck;
using Ember.Wire;
using Xunit;

public class DeckBookTests
{
    readonly Catalogue source = Catalogue.Parse(File.ReadAllText(Path.Combine(AppContext.BaseDirectory, "cards.json")));

    [Fact]
    public void RefreshTracksDeckIdAndLogoutRestoresLocalSelection()
    {
        var book = new DeckBook(source, source.Defaults());
        book.Cycle(-1);
        var local = book.Current;
        var a = local.Copy() with { Id = "a" };
        var b = local.Copy() with { Id = "b" };
        var profile = new Profile("user", 0, [], [], [a, b]);
        book.ApplyProfile(profile);
        Assert.Same(a, book.Current);
        book.Cycle(1);
        book.ApplyProfile(profile with { Decks = [b, a] });
        Assert.Same(b, book.Current);
        book.ApplyProfile(profile with { Decks = [a] });
        Assert.Same(a, book.Current);
        Assert.Throws<InvalidOperationException>(() => book.SaveLocal(null, a, _ => Assert.Fail()));
        book.UseLocal();
        Assert.Same(local, book.Current);
    }

    [Fact]
    public void LocalChangesBecomeVisibleOnlyAfterPersistence()
    {
        var book = new DeckBook(source, source.Defaults());
        var first = book.Current;
        var draft = first.Copy() with { Name = "new" };
        Assert.Throws<IOException>(() => book.SaveLocal(null, draft, _ => throw new IOException()));
        Assert.Same(first, book.Current);
        Assert.Equal(11, book.Decks.Count);
        book.SaveLocal(null, draft, next => Assert.Same(draft, next[11]));
        Assert.Same(draft, book.Current);
        var edited = draft with { Name = "edited" };
        book.SaveLocal(draft, edited, next => Assert.Same(edited, next[11]));
        book.SaveLocal(edited, null, next => Assert.Equal(11, next.Count));
        Assert.Same(first, book.Current);
    }

    [Fact]
    public void RoomFacesSurviveWaitingButNeverChangeDeckValidation()
    {
        var book = new DeckBook(source, source.Defaults());
        var cards = new BattleCards(book.Cards);
        int id = book.Current.Cards[0];
        var original = book.Cards[id];
        cards.Accept(new Reply { Token = "host", Faces = { new Face { Id = id, Name = "room", Faction = 2 } } });
        cards.Accept(new Reply { View = new View { Phase = ViewPhase.Mulligan } });
        Assert.Equal("room", cards[id].Name);
        Assert.Same(book.Cards[9101],cards[9101]);
        Assert.Equal(80500,cards[80500].Id);
        Assert.True(book.Current.Playable(book));
        Assert.Same(original, book.Cards[id]);
        cards.Reset();
        Assert.Same(original, cards[id]);
    }
}
