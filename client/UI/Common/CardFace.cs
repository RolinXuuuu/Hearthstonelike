using static Ember.Presentation.Palette;
using Ember.Model;
using Godot;

namespace Ember.UI;

internal sealed partial class CardRenderer
{
    readonly Node root;
    readonly UiCanvas ui;

    public CardRenderer(Node root,UiCanvas ui) {
        this.root=root;
        this.ui=ui;
    }
    public static string CardRole(Card card)=>Role(card);
    static string Role(Card c)=>c.Kind switch {"unit"=>"随从","secret"=>"奥秘","weapon"=>"武器","location"=>"地标","hero"=>"英雄","power"=>"技能",_=>"法术"};
    readonly Dictionary<(string,int,float,float),(string,int)> descriptions=[];
    internal (string,int) RuleLines(string text,int max,float width,float height) {
        var key=(text,max,width,height);
        if(descriptions.TryGetValue(key,out var result))return result;
        int size=max;
        while(true) {
            float Measure(string s)=>ui.Fonts.Bold.GetStringSize(s,fontSize:size).X;
            var lines=CardTypography.Wrap(text,width,Measure);
            var bounds=ui.Fonts.Bold.GetMultilineStringSize(lines,HorizontalAlignment.Center,-1,size,-1,TextServer.LineBreakFlag.Mandatory);
            if(size<=7 || (bounds.X<=width && bounds.Y<=height))return descriptions[key]=(lines,size);
            size--;
        }
    }
    public Label Stat(string kind,int value,float x,float y,float size,Control parent,bool wounded=false) {
        Jewel(kind,x,y,size,parent);
        int font=(int)(size*(value>=10?.48:.61));
        return ui.Text(value.ToString(),x-size*.6f,y-size*.56f,size*1.2f,size*1.08f,font,wounded?new Color("ffdf94"):Colors.White,parent,face:ui.Fonts.Digits,outline:Math.Max(2,(int)(size*.092f)));
    }
    public Control Face(Card c,float x,float y,float w,Control parent,int count=0,bool playable=false) {
        float h=w*1.41f, unit=w/240;
        var root=ui.Group(x,y,w,h,parent);
        ui.Shadow(0,0,w,h,root,false,playable?new Color("78ff56e6"):null,(int)(w*.093f));
        Stamp((front??=new(this.root,false))[c.Faction],0,0,w,h,root);
        var isUnit=c.Kind=="unit";
        float width=isUnit?.753f:.804f;
        ui.Plate(w*(1-width)*.5f,h*.039f,w*width,h*.431f,Ink,root,unit*18,unit*5.4f,isUnit,Brass,$"Art/{c.Id}",playable);
        Print(c,w,root);
        if(count>0) {
            ui.Plate(.74f*w,0,.28f*w,.17f*w,Ink,root,unit*8,unit*3);
            ui.Text($"×{count}",.74f*w,0,.28f*w,.17f*w,(int)(unit*20),Gold,root,face:ui.Fonts.Digits);
        }
        return root;
    }
    void Print(Card c,float w,Control root) {
        float h=w*1.41f,unit=w/240;
        bool isUnit=c.Kind=="unit";
        int nameSize=(int)(unit*23);
        while(nameSize>9 && ui.Fonts.Bold.GetStringSize(c.Name,fontSize:nameSize).X>w*.806f)nameSize--;
        ui.Text(c.Name,0,h*.48f,w,h*.119f,nameSize,Ivory,root,face:ui.Fonts.Bold,outline:Math.Max(2,(int)(unit*3.6f)));
        if(c.Rarity!="")Jewel(c.Rarity,w*.5f,h*.608f,w*.106f,root);
        var (copy,font)=RuleLines(c.Text,(int)(unit*18.4f),w*.70f,h*.213f);
        var desc=ui.Text(copy,w*.145f,h*.638f,w*.71f,h*.216f,font,new Color("311d19"),root,face:ui.Fonts.Bold);
        desc.AutowrapMode=TextServer.AutowrapMode.Arbitrary;desc.AddThemeConstantOverride("line_spacing",0);
        var role=TypeLine(c);
        ui.Text(role,w*.265f,h*.858f,w*.47f,h*.105f,(int)(unit*Math.Min(17,96/role.Length)),Ivory,root,face:ui.Fonts.Bold,outline:2);
        Stat("energy",c.Cost,w*.104f,w*.118f,w*.272f,root);
        if(isUnit || c.Kind=="weapon")Stat("attack",c.Attack,.105f*w,h*.924f,w*.253f,root);
        if(isUnit || c.Kind is "weapon" or "location")
            Stat(isUnit?"heart":"durability",c.Health,.895f*w,h*.924f,w*.253f,root);
    }
}
