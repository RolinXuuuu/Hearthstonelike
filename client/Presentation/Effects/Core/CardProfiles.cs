using Ember.Model;

namespace Ember.Presentation;

public enum Motif { Strike, Fire, Frost, Tide, Light, Heal, Ward, Portal, Stars, Mist, Ember, Rune, Shatter, Ash }
public enum Delivery { Touch, Bolt, Wave, Rain, Aura }
public record Preset(Motif Style,string Color,Delivery Path=Delivery.Touch,float Power=1,float Flight=.21f);

public static class CardProfiles
{
    public static IReadOnlyDictionary<int,Preset> BuiltIn { get; } = Build(Catalogue.BuiltIn);

    static IReadOnlyDictionary<int,Preset> Build(Catalogue data) {
        var profiles=new Dictionary<int,Preset>();
        var shared=new Dictionary<Preset,Preset>();
        foreach(var card in data.Cards) {
            var hue=card.Faction==0?"e5b773":data.Roster.Heroes[card.Faction].Color;
            var effect=card.Kind switch {
                "power" => Power(data.Roster.Heroes[card.Faction].Power.Effect,hue),
                "unit" when card.Keywords.Contains("STEALTH") => new Preset(Motif.Mist,hue,Delivery.Aura),
                "unit" when card.Keywords.Contains("DIVINE_SHIELD") => new Preset(Motif.Ward,"ffdc68",Delivery.Aura),
                "unit" => new Preset(Motif.Portal,hue,Delivery.Aura,card.Rarity=="LEGENDARY"?1.4f:1),
                "secret" => new Preset(Motif.Rune,hue,Delivery.Aura),
                "weapon" => new Preset(Motif.Strike,hue),
                "location" or "hero" => new Preset(Motif.Stars,hue,Delivery.Rain,1.38f,.4f),
                "spell" => Spell(card,hue),
                _ => throw new InvalidDataException($"缺少表现类型：{card.Kind}")
            };
            shared.TryAdd(effect,effect);
            profiles.Add(card.Id,shared[effect]);
        }
        return profiles;
    }

    static Preset Power(string effect,string hue) => effect switch {
        "armor" => new(Motif.Ward,"ffd29c",Delivery.Aura,1.12f),
        "ping" => new(Motif.Fire,"ff7931",Delivery.Bolt,.73f,.28f),
        "hunt" => new(Motif.Strike,hue,Delivery.Bolt,1.12f,.24f),
        "recruit" => new(Motif.Light,"ffe782",Delivery.Aura),
        "heal" => new(Motif.Heal,"9cffe0",Delivery.Aura,1,.25f),
        "dagger" => new(Motif.Mist,hue,Delivery.Touch),
        "totem" => new(Motif.Tide,"7fb9ff",Delivery.Wave),
        "tap" => new(Motif.Rune,hue,Delivery.Aura),
        "shift" => new(Motif.Ember,hue,Delivery.Wave),
        "fury" => new(Motif.Strike,hue,Delivery.Aura),
        "ghoul" => new(Motif.Portal,hue,Delivery.Aura),
        _ => throw new InvalidDataException($"未知英雄技能：{effect}")
    };

    static Preset Spell(Card card,string hue) {
        var (style,color)=card.School switch {
            "FIRE" => (Motif.Fire,"ff6728"), "FROST" => (Motif.Frost,"74eaff"),
            "ARCANE" => (Motif.Stars,"e4a4ff"), "FEL" => (Motif.Ember,"99ff32"),
            "HOLY" => (Motif.Light,"ffdf83"), "SHADOW" => (Motif.Mist,"b07eff"),
            "NATURE" => (Motif.Tide,"52efad"), _ => (Motif.Rune,hue)
        };
        var path=card.Id switch {
            1069502 or 1069629 or 1069635 => Delivery.Rain,
            1069508 or 1069519 or 1069532 or 1080648 or 1057847 or 1000447 => Delivery.Wave,
            1000291 or 1000773 or 1069707 or 1120459 => Delivery.Aura,
            _ => Delivery.Bolt
        };
        if(path==Delivery.Aura)style=Motif.Heal;
        float strength=Math.Clamp(.73f+card.Cost*.1f,.73f,1.7f);
        float flight=path switch {
            Delivery.Rain=>.48f, Delivery.Bolt when style==Motif.Fire=>.42f,
            Delivery.Bolt when style==Motif.Frost=>.35f, _=>.29f
        };
        return new(style,color,path,strength,flight);
    }
}
