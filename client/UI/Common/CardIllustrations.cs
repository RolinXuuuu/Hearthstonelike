using Ember.Model;
using Godot;

namespace Ember.UI;

internal sealed class CardIllustrations
{
    readonly Dictionary<int,string> kinds=[];
    readonly Dictionary<int,int> sources=[];
    readonly Dictionary<int,Texture2D> cache=[];
    readonly Queue<int> order=[];

    public void Configure(IEnumerable<Card> cards) {
        foreach(var card in cards) {
            if(card.Limit>0) kinds[card.Id]=card.Kind;
            else if(int.TryParse(card.Art,out var source) && source!=card.Id) sources[card.Id]=source;
        }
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
        // Detail crops of the supplied artwork for the related powers and generated cards.
        id=sources.GetValueOrDefault(id,id);
        id=id switch {
            9101=>1076302,9102=>1069501,9103=>1069546,9104=>1000757,9105=>1069707,
            9106=>1069521,9107=>1129849,9108=>1000919,9109=>1069688,9110=>1069558,9111=>1069553,
            9001=>1000642,9002=>1000421,9003=>1001008,9004=>1000830,9005=>1000513,9006=>1069629,
            9007=>1000397,9008=>1069550,9009=>1069500,_=>id
        };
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
