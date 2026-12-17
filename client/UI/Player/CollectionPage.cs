using static Ember.Presentation.Palette;
using static Ember.UI.UiCanvas;
using Ember.Model;
using Godot;

namespace Ember.UI;

internal sealed class CollectionPage(UiCanvas ui,UiPages pages,UiDialogs dialogs,CardRenderer prints,CardInspector inspector,DeckBook book,Action home,Action<int,int> buy)
{
    const int Size=12;
    bool shop,missing;
    int page;
    CardQuery query=new();
    LineEdit search=null!;
    Control? grid;

    public void Open(bool store) {
        shop=store;page=0;query=new();missing=false;
        pages.Screen(shop?"shop":"collection");grid=null;
        ui.RectAt(0,0,1600,900,new Color("13102199"));
        ui.Tool("arrow-left","返回",34,21,61,home);
        ui.Btn("卡牌收藏",129,22,181,58,()=>Open(false),!shop,21,icon:"layers");
        ui.Btn("商城",323,22,150,58,()=>Open(true),shop,21,icon:"sparkles");
        search=ui.Field("","搜索卡牌",568,24,322,54,24);
        search.TextChanged+=text=>Filter(query with{Text=text.Trim()});
        Draw();
    }

    void Filter(CardQuery next) {query=next;page=0;Draw();}

    public void Draw() {
        inspector.HidePreview();
        if(grid!=null){grid.Hide();grid.QueueFree();}
        grid=ui.Group(0,0,1600,900);
        var p=book.Account!;
        var cards=book.Cards.Values.Where(c=>p.Prices.ContainsKey(c.Id)).OrderBy(c=>c.Cost).ThenBy(c=>c.Id).ToList();
        int total=cards.Sum(c=>book.Owned(c.Id)),capacity=cards.Sum(c=>c.Limit);
        ui.Text($"已收集   {total} / {capacity} 张",905,24,260,54,20,Ivory,grid,face:ui.Fonts.Bold,outline:4);
        ui.Text($"{p.Gold} 金币",1147,24,157,54,24,Gold,grid,face:ui.Fonts.Bold,outline:4);
        if(shop) {
            var fill=ui.Btn("一键补齐 · 0 金币",1315,22,246,58,()=>buy(0,0),true,20,grid,"sparkles");
            Disable(fill,!cards.Any(c=>p.Prices[c.Id]==0 && book.Owned(c.Id)<c.Limit));
        } else ui.Btn("前往商城",1315,22,246,58,()=>Open(true),true,21,grid,"sparkles");
        int slot=0;
        foreach(int f in new[]{-1,0}.Concat(book.Roster.Heroes.Keys)) {
            ui.Btn(f==-1?"全部":Factions[f],35+107*slot++,105,103,45,()=>Filter(query with{Group=f}),query.Group==f,17,grid);
        }
        if(shop)ui.Btn("未集齐",1433,105,126,45,()=>{missing=!missing;page=0;Draw();},missing,18,grid);
        pages.Note=ui.Text("",980,814,566,53,20,Gold,grid,HorizontalAlignment.Right,ui.Fonts.Bold,outline:4);
        var pool=cards.Where(c=>shop?(!missing || book.Owned(c.Id)<c.Limit):book.Owned(c.Id)>0).ToList();
        var result=pool.Where(query.Matches).ToList();
        int n=query.ExtraCount+(query.Cost>=0?1:0);
        ui.Btn(n==0?"筛选":$"筛选 · {n}",55,810,162,55,()=>CardFilters.Show(ui,dialogs,query,q=>pool.Count(q.Matches),Filter),n>0,19,grid,"search");
        ui.Text($"{result.Count} 种卡牌",231,810,176,55,20,Ivory,grid,face:ui.Fonts.Bold,outline:2);
        if(n>0 || query.Group>=0 || query.Text!="" || missing)ui.Tool("rotate-ccw","清除筛选",408,810,55,()=>{
            missing=false;search.Text="";Filter(new());
        },grid);
        int last=Math.Max(0,(result.Count-1)/Size);
        page=Math.Clamp(page,0,last);
        int k=0;
        foreach(var c in result.Skip(page*Size).Take(Size)) {
            int owned=book.Owned(c.Id),price=p.Prices[c.Id];
            float x=84+k%6*250,y=174+k/6*314;
            var card=ui.Hit(x,y,180,254,()=>inspector.Examine(c),grid);
            prints.Face(c,0,0,180,card,owned);
            inspector.Hover(card,c);
            if(shop && owned<c.Limit) {
                var button=ui.Btn($"{price} 金币",x,y+259,180,43,()=>buy(c.Id,owned+1),true,18,grid,"plus");
                button.TooltipText="领取一张"+c.Name;
                Disable(button,price>p.Gold);
            } else ui.Text(owned==c.Limit?"已集齐":$"已收集  {owned} / {c.Limit}",x,y+259,180,43,19,owned==c.Limit?Jade:Gold,grid,face:ui.Fonts.Bold,outline:4);
            k++;
        }
        if(result.Count==0)ui.Text(missing && total==capacity?"已集齐全部卡牌":"未找到卡牌",400,360,800,140,33,Dim,grid,face:ui.Fonts.Bold);
        Disable(ui.Tool("chevron-left","上一页",648,809,57,()=>{page--;Draw();},grid),page==0);
        Disable(ui.Tool("chevron-right","下一页",895,809,57,()=>{page++;Draw();},grid),page==last);
        ui.Text($"{page+1}  /  {last+1}",709,809,182,57,25,Ivory,grid,face:ui.Fonts.Digits,outline:4);
    }
}
