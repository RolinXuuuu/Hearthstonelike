using Ember.Model;
using Godot;
using static Ember.UI.UiSkin;

namespace Ember.UI;

internal sealed class CollectionPage(UiSkin ui,DeckBook book,Action home,Action<int,int> buy)
{
    const int Size=12;
    bool shop,missing;
    int page,group=-1;
    string term="";
    Control? grid;

    public void Open(bool store) {
        shop=store;page=0;group=-1;term="";missing=false;
        ui.Screen("collection");grid=null;
        ui.RectAt(0,0,1600,900,new Color("13102199"));
        ui.Tool("arrow-left","返回",34,21,61,home);
        ui.Btn("卡牌收藏",129,22,181,58,()=>Open(false),!shop,21,icon:"layers");
        ui.Btn("商城",323,22,150,58,()=>Open(true),shop,21,icon:"sparkles");
        var search=ui.Field("","搜索卡牌",568,24,322,54,24);
        search.TextChanged+=text=>{term=text.Trim();page=0;Draw();};
        Draw();
    }

    public void Draw() {
        ui.HidePreview();
        if(grid!=null){grid.Hide();grid.QueueFree();}
        grid=ui.Group(0,0,1600,900);
        var p=book.Account!;
        var cards=book.Cards.Values.Where(c=>p.Prices.ContainsKey(c.Id)).OrderBy(c=>c.Cost).ThenBy(c=>c.Id).ToList();
        int total=cards.Sum(c=>book.Owned(c.Id));
        ui.Text($"已收集   {total} / {cards.Count*2} 张",919,24,230,54,21,Ivory,grid,face:ui.bold,outline:4);
        ui.Text($"{p.Gold} 金币",1147,24,157,54,24,Gold,grid,face:ui.bold,outline:4);
        if(shop) {
            var fill=ui.Btn("一键补齐 · 0 金币",1315,22,246,58,()=>buy(0,0),true,20,grid,"sparkles");
            Disable(fill,!cards.Any(c=>p.Prices[c.Id]==0 && book.Owned(c.Id)<2));
        } else ui.Btn("前往商城",1315,22,246,58,()=>Open(true),true,21,grid,"sparkles");
        for(int i=-1;i<=2;i++) {
            int f=i;
            ui.Btn(f==-1?"全部":Factions[f],38+128*(f+1),105,117,45,()=>{group=f;page=0;Draw();},group==f,18,grid);
        }
        if(shop)ui.Btn("未集齐",568,105,132,45,()=>{missing=!missing;page=0;Draw();},missing,18,grid);
        ui.Note=ui.Text("",750,101,800,53,20,Gold,grid,HorizontalAlignment.Right,ui.bold,outline:4);
        var result=cards.Where(c=>(shop?(!missing || book.Owned(c.Id)<2):book.Owned(c.Id)>0) &&
            (group<0 || c.Faction==group) && (c.Name.Contains(term)||c.Text.Contains(term))).ToList();
        int last=Math.Max(0,(result.Count-1)/Size);
        page=Math.Clamp(page,0,last);
        int k=0;
        foreach(var c in result.Skip(page*Size).Take(Size)) {
            int owned=book.Owned(c.Id),price=p.Prices[c.Id];
            float x=84+k%6*250,y=174+k/6*314;
            var card=ui.Hit(x,y,180,254,parent:grid);
            ui.Face(c,0,0,180,card,owned);
            ui.Hover(card,c);
            card.MouseDefaultCursorShape=Control.CursorShape.Arrow;
            if(shop && owned<2) {
                var button=ui.Btn($"{price} 金币",x,y+259,180,43,()=>buy(c.Id,owned+1),true,18,grid,"plus");
                button.TooltipText="领取一张"+c.Name;
                Disable(button,price>p.Gold);
            } else ui.Text(owned==2?"已集齐":"已收集  1 / 2",x,y+259,180,43,19,owned==2?Jade:Gold,grid,face:ui.bold,outline:4);
            k++;
        }
        if(result.Count==0)ui.Text(missing && total==cards.Count*2?"已集齐全部卡牌":"未找到卡牌",400,360,800,140,33,Dim,grid,face:ui.bold);
        Disable(ui.Tool("chevron-left","上一页",648,809,57,()=>{page--;Draw();},grid),page==0);
        Disable(ui.Tool("chevron-right","下一页",895,809,57,()=>{page++;Draw();},grid),page==last);
        ui.Text($"{page+1}  /  {last+1}",709,809,182,57,25,Ivory,grid,face:ui.digits,outline:4);
    }
}
