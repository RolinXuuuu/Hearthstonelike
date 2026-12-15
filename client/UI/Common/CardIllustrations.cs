using Ember.Model;
using Godot;

namespace Ember.UI;

internal sealed class CardIllustrations
{
    readonly Dictionary<int,string> kinds=[];
    readonly Dictionary<int,Texture2D> cache=[];
    readonly Queue<int> order=[];

    public void Configure(IEnumerable<Card> cards) {
        foreach(var card in cards) if(card.Limit>0) kinds[card.Id]=card.Kind;
    }

    // Coordinates are measured on a 404 x 558 source. Each frame has its own art aperture.
    static Rect2I Aperture(string kind,Vector2I size) {
        var region=kind switch {
            "unit"=>new Rect2I(102,65,182,188),
            "weapon"=>new Rect2I(111,106,180,143),
            "location"=>new Rect2I(100,91,224,177),
            "hero"=>new Rect2I(111,112,184,147),
            _=>new Rect2I(103,112,200,139)
        };
        return new Rect2I(region.Position*size/new Vector2I(404,558), region.Size*size/new Vector2I(404,558));
    }

    public Texture2D? Get(int id) {
        if(!kinds.TryGetValue(id,out var kind)) return null;
        if(cache.TryGetValue(id,out var texture))return texture;
        using var source=typeof(CardIllustrations).Assembly.GetManifestResourceStream($"hearthstonelike.cards.{id}.png");
        if(source==null)return null;
        var bytes=new byte[checked((int)source.Length)];
        source.ReadExactly(bytes);
        using var card=new Image();
        if(card.LoadPngFromBuffer(bytes)!=Error.Ok)throw new InvalidDataException($"卡图解析失败：{id}");
        using var art=card.GetRegion(Aperture(kind,card.GetSize()));
        art.GenerateMipmaps();
        texture=ImageTexture.CreateFromImage(art);
        if(order.Count>=96)cache.Remove(order.Dequeue());
        cache[id]=texture;
        order.Enqueue(id);
        return texture;
    }
}
