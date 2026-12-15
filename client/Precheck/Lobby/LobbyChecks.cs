using Ember.Model;
using Ember.Wire;

namespace Ember.Precheck;

public static class LobbyChecks
{
    public static string? EntryError(DeckBook book,Op op,string room)
    {
        if (book.Current.EntryIssue(book) is {} issue) return issue;
        if (op==Op.Join && (room.Length!=6 || !room.All(char.IsAsciiDigit))) return "请输入六位房间码";
        return null;
    }
}
