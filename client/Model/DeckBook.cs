namespace Ember.Model;

public sealed class DeckBook(Catalogue catalogue, List<Deck> decks)
{
    List<Deck> local = decks;
    int localIndex, accountIndex;

    public IReadOnlyDictionary<int, Card> Cards { get; } = catalogue.Cards.ToDictionary(c => c.Id);
    public Roster Roster { get; } = catalogue.Roster;
    public Profile? Account { get; private set; }
    public IReadOnlyList<Deck> Decks => Account?.Decks ?? local;
    public int Selected => Account == null ? localIndex : accountIndex;
    public Deck Current => Decks[Selected];
    public int Owned(int id) => Account?.Owned.GetValueOrDefault(id) ?? Cards.GetValueOrDefault(id)?.Limit ?? 0;

    public void Cycle(int step)
    {
        int next = (Selected + step % Decks.Count + Decks.Count) % Decks.Count;
        if (Account == null) localIndex = next;
        else accountIndex = next;
    }

    // A refresh may reorder decks or remove the selected one on another device.
    public void ApplyProfile(Profile profile, string? selectId = null)
    {
        if (Account != null) selectId ??= Current.Id;
        accountIndex = Math.Max(0, profile.Decks.FindIndex(d => d.Id == selectId));
        Account = profile;
    }

    public void UseLocal() => Account = null;

    public void SaveLocal(Deck? original, Deck? draft, Action<List<Deck>> persist)
    {
        if (Account != null || (original != null && original != Current))
            throw new InvalidOperationException("Not editing the current local deck.");

        if (draft != null && !Roster.Valid(draft.Faction, draft.Cards, false))
            throw new InvalidDataException("套牌不符合职业构筑规则");
        var next = local.ToList();
        int index = localIndex;
        if (draft == null) {
            ArgumentNullException.ThrowIfNull(original);
            if (next.Count == 1) throw new InvalidOperationException("Cannot delete the last deck.");
            next.RemoveAt(index);
            index = 0;
        } else if (original == null) {
            index = next.Count;
            next.Add(draft);
        } else next[index] = draft;

        persist(next);
        local = next;
        localIndex = index;
    }
}
