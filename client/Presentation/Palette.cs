using Ember.Model;
using Godot;
using System.Collections.Frozen;

namespace Ember.Presentation;

internal static class Palette
{
    public static readonly Color Ink=new("15111c"), Naval=new("20314b"), Wine=new("682e37"),
        Gold=new("ffce71"), Brass=new("ca9652"), Ivory=new("fff3d5"), Dim=new("d5c2a8"),
        Aqua=new("78e7ff"), Jade=new("a6fa8c"), Coral=new("ff9873"), Parchment=new("f8d8a0");

    static readonly FrozenDictionary<int,Color> ClassColors=Catalogue.BuiltIn.Classes.ToFrozenDictionary(
        hero=>hero.Id,hero=>new Color(hero.Color));
    public static readonly FrozenDictionary<int,string> Factions=Catalogue.BuiltIn.Classes
        .Select(hero=>new KeyValuePair<int,string>(hero.Id,hero.Name)).Append(new(0,"中立")).ToFrozenDictionary();
    public static readonly FrozenDictionary<int,string> Leaders=Catalogue.BuiltIn.Classes.ToFrozenDictionary(
        hero=>hero.Id,hero=>hero.Hero);
    public static Color Accent(int faction)=>ClassColors.GetValueOrDefault(faction,Gold);
    public static Color Suit(int faction)=>faction==0?new Color("493f51"):Ink.Lerp(Accent(faction),.38f);
}
