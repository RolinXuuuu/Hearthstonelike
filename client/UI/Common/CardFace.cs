using Ember.Model;
using Godot;
using static Godot.GodotObject;
using V=Godot.Vector2;

namespace Ember.UI;

internal sealed partial class UiSkin
{
    Control? preview, previewOwner;
    public static Color Accent(int f)=>ClassColors.GetValueOrDefault(f,Gold);
    public static Color Suit(int f)=>f==0?new Color("493f51"):Ink.Lerp(Accent(f),.38f);
    public static string CardBack(int faction)=>faction==2?"UI/frost_back":"UI/back";
    static string Role(Card c)=>c.Kind switch {"unit"=>"随从","secret"=>"奥秘","weapon"=>"武器","location"=>"地标","hero"=>"英雄","power"=>"技能",_=>"法术"};
    readonly Dictionary<(string,int,float),string> descriptions=[];
    string Lines(string text,int font,float width) {
        var key=(text,font,width);
        if(descriptions.TryGetValue(key,out var result))return result;
        float Width(string s)=>bold.GetStringSize(s,fontSize:font).X;
        if(Width(text)<=width || text.Contains('\n'))return descriptions[key]=text;
        // 两行短句优先在标点或动词前断开，保持数字和量词相邻。
        result=text;float best=float.MaxValue;
        for(int i=1;i<text.Length;i++) {
            if(char.IsSurrogate(text[i]) || "，：。、！+".Contains(text[i]) || char.IsDigit(text[i-1]))continue;
            string a=text[..i].TrimEnd(),b=text[i..].TrimStart();
            float left=Width(a),right=Width(b);
            if(Math.Max(left,right)>width)continue;
            float cost=Math.Abs(left-right);
            if(a.EndsWith('，')||a.EndsWith('：')||b.StartsWith("造成")||b.StartsWith("恢复")||b.StartsWith("攻击"))cost-=font*4;
            if(cost<best){best=cost;result=a+"\n"+b;}
        }
        return descriptions[key]=result;
    }
    public void Stat(string kind,int value,float x,float y,float size,Control parent,bool wounded=false) {
        float radius=size/2;
        if(kind=="energy")Art("UI/energy",x-radius,y-radius,size,size,parent);
        else {
            var edge=kind=="heart"?new Color("ff8868"):Gold;
            Plate(x-radius,y-radius,size,size,kind=="heart"?new Color("be1d2c"):new Color("dc8d19"),parent,
                  size*.27f,size*.115f,kind!="heart",edge);
        }
        int font=(int)(size*(value>=10?.52:.66));
        Text(value.ToString(),x-size*.6f,y-size*.58f,size*1.2f,size*1.08f,font,wounded?new Color("ffdf94"):Colors.White,parent,face:digits,outline:(int)(size*.105f));
    }
    public Control Face(Card c,float x,float y,float w,Control parent,int count=0,bool playable=false) {
        float h=w*1.41f, unit=w/240;
        var root=Group(x,y,w,h,parent);
        Shadow(0,0,w,h,root,false,playable?new Color("78ff56e6"):null,(int)(w*.093f));
        var ground=Suit(c.Faction);var trim=Accent(c.Faction);
        Plate(0,0,w,h,ground,root,w*.102f,unit*9,false,trim,lit:playable);
        Plate(w*.064f,h*.48f,w*.872f,h*.477f,Parchment,root,unit*11,unit*4,false,Brass);
        var isUnit=c.Kind=="unit";
        Plate(w*(isUnit?.085f:.055f),h*.03f,w*(isUnit?.83f:.89f),h*.558f,Ink,root,unit*19,unit*7,isUnit,trim,$"Art/{c.Id}");
        Plate(-.016f*w,h*.481f,w*1.032f,h*.149f,ground,root,w*.071f,unit*4.5f,false,Gold);
        int nameSize=(int)(unit*24);
        while(nameSize>10 && bold.GetStringSize(c.Name,fontSize:nameSize).X>w*.86f) nameSize--;
        Text(c.Name,0,h*.48f,w,h*.146f,nameSize,Ivory,root,face:bold,outline:(int)(unit*3.9f));
        int font=(int)(unit*18.4f);
        while(font>9 && bold.GetMultilineStringSize(c.Text,HorizontalAlignment.Center,w*.81f,font,
            -1,TextServer.LineBreakFlag.Mandatory|TextServer.LineBreakFlag.GraphemeBound).Y>h*.217f) font--;
        var desc=Text(Lines(c.Text,font,w*.81f),w*.092f,h*.635f,w*.816f,h*.22f,font,new Color("281819"),root,face:bold);
        desc.AutowrapMode=TextServer.AutowrapMode.Arbitrary;desc.AddThemeConstantOverride("line_spacing",0);
        Plate(w*.268f,h*.864f,w*.464f,h*.105f,ground,root,unit*10,unit*3,false,Brass);
        Text(Role(c),w*.265f,h*.863f,w*.47f,h*.104f,(int)(unit*17),Ivory,root,face:bold);
        Stat("energy",c.Cost,w*.084f,w*.105f,w*.258f,root);
        if(isUnit || c.Kind=="weapon") {
            Stat("attack",c.Attack,.095f*w,h*.928f,w*.23f,root);
        }
        if(isUnit || c.Kind is "weapon" or "location") {
            Stat("heart",c.Health,.905f*w,h*.928f,w*.23f,root);
        }
        if(count>0) {
            Plate(.74f*w,0,.28f*w,.17f*w,Ink,root,unit*8,unit*3);
            Text($"×{count}",.74f*w,0,.28f*w,.17f*w,(int)(unit*20),Gold,root,face:digits);
        }
        return root;
    }
    public void Hover(Control item,Card card,bool inHand=false) {
        item.MouseEntered+=()=>{
            if(Selecting || ModalOpen || !item.IsVisibleInTree())return;
            HidePreview();previewOwner=item;
            const float w=271;
            var p=item.GlobalPosition;
            var x=inHand?p.X+item.Size.X/2-w/2:p.X+item.Size.X+21;
            if(x>1600-w-18)x=p.X-w-20;
            var y=inHand?900-w*1.41f-23:Math.Clamp(p.Y-64,15,900-w*1.41f-14);
            preview=Face(card,Math.Clamp(x,14,1586-w),y,w,Stage);
            preview.ZIndex=45;
            var tween=preview.CreateTween().SetParallel();
            tween.TweenProperty(preview,"scale",V.One,.13).From(V.One*.81f).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
            tween.TweenProperty(preview,"position:y",y,.13).From(y+(inHand?90:10)).SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
            Sound("in_game_hover",-20);
        };
        item.MouseExited+=()=>{if(previewOwner==item)HidePreview();};
    }
    public void HidePreview(){if(IsInstanceValid(preview)){preview!.Hide();preview.QueueFree();}previewOwner=null;preview=null;}
}
