namespace Ember.Model;

public sealed record CardQuery(int Group=-1,int Cost=-1,string Text="",string Kind="",string Rarity="",
    string Race="",string School="",bool? Live=null)
{
    public bool Matches(Card card) => card.Limit>0 && (Group<0 || card.ClassIds.Contains(Group)) &&
        (Cost<0 || Math.Min(7,card.Cost)==Cost) && (Live==null || card.Implemented==Live) &&
        (Kind=="" || card.Kind==Kind || Kind=="spell" && card.Kind=="secret") &&
        (Rarity=="" || card.Rarity==Rarity) && (Race=="" || card.Races.Contains(Race)) &&
        (School=="" || card.School==School) && (Text=="" || card.Name.Contains(Text,StringComparison.OrdinalIgnoreCase) ||
         card.Text.Contains(Text,StringComparison.OrdinalIgnoreCase));

    public int ExtraCount=>(Kind==""?0:1)+(Rarity==""?0:1)+(Race==""?0:1)+(School==""?0:1);
}
