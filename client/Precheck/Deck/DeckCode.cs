using System.Buffers.Binary;
using System.Security.Cryptography;
using Ember.Model;

namespace Ember.Precheck;

public static class DeckCode
{
    const string Prefix="HL1-";
    const int Signature=6;
    const int MaxBytes=2+30*4+Signature;
    public const int MaxLength=4+4*((MaxBytes+2)/3);

    // Order matters for seeded games. Account IDs, revisions and names stay local.
    public static string Encode(Deck deck) {
        if(deck.Cards.Count>30 || deck.Faction is <1 or >255)throw new ArgumentException("无效套牌");
        Span<byte> data=stackalloc byte[2+4*deck.Cards.Count+Signature];
        data[0]=(byte)deck.Faction;
        data[1]=(byte)deck.Cards.Count;
        for(int i=0;i<deck.Cards.Count;i++)BinaryPrimitives.WriteInt32LittleEndian(data[(2+i*4)..],deck.Cards[i]);
        SHA256.HashData(data[..^Signature]).AsSpan(0,Signature).CopyTo(data[^Signature..]);
        return Prefix+Convert.ToBase64String(data);
    }

    public static string? Import(string text,DeckBook book,out Deck? deck) {
        deck=null;
        if(text.Length>MaxLength+16)return "套牌码过长";
        text=text.Trim();
        if(!text.StartsWith(Prefix,StringComparison.Ordinal))return "套牌码版本不支持";
        Span<byte> bytes=stackalloc byte[MaxBytes];
        if(!Convert.TryFromBase64Chars(text.AsSpan(Prefix.Length),bytes,out int length) ||
           length<2+Signature || length!=2+Signature+4*bytes[1])return "套牌码长度错误";
        var data=bytes[..length];
        if(!SHA256.HashData(data[..^Signature]).AsSpan(0,Signature).SequenceEqual(data[^Signature..]) ||
           !text.AsSpan(Prefix.Length).SequenceEqual(Convert.ToBase64String(data)))return "套牌码校验失败";
        if(!book.Roster.Heroes.TryGetValue(data[0],out var hero))return "未知职业";
        var copy=new Deck(hero.Name+" · 导入",hero.Id,[]);
        for(int i=0;i<data[1];i++) {
            int id=BinaryPrimitives.ReadInt32LittleEndian(data[(2+4*i)..]);
            if(!book.Cards.TryGetValue(id,out var c) || c.Limit==0)return $"未知收藏牌 {id}";
            if(copy.AddError(c,book) is {} error)return $"「{c.Name}」{error}";
            copy.Cards.Add(id);
        }
        deck=copy;
        return null;
    }
}
