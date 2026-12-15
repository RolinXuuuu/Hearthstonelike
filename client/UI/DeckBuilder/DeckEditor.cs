using Ember.Model;
using Ember.Precheck;
using Godot;
using static Ember.UI.UiSkin;

namespace Ember.UI;

internal sealed class DeckEditor(UiSkin ui,DeckBook book,Action Home,Action<Deck?,Deck?> Store)
{
    Deck draft=null!;
    int filter=-1,group=-1,offset;
    string term="";
    Control? grid;
    ScrollContainer? library;
    bool creating;
    public void Edit() {
        draft=book.Current.Copy();creating=false;term="";group=-1;filter=-1;offset=0;Editor();
    }
    void Editor() {
        ui.Screen("builder");grid=null;library=null;
        ui.RectAt(0,0,1600,900,new Color("13102187"));
        ui.Plate(1122,-24,495,950,Ink,cut:28,lip:10);
        ui.Tool("arrow-left","返回",34,21,61,Home);
        ui.Text("套牌构筑",115,15,260,70,40,Gold,align:HorizontalAlignment.Left,face:ui.titleFont,outline:4);
        if(book.Account!=null)ui.Text("我的收藏",426,23,228,56,21,Dim,face:ui.bold,outline:4);
        var search=ui.Field(term,"搜索卡牌",723,25,349,53,24);
        search.TextChanged+=s=>{term=s.Trim();offset=0;Grid();};
        var name=ui.Field(draft.Name,"套牌名称",1157,24,274,54,12);
        name.TextChanged+=s=>draft=draft with{Name=s};
        ui.Tool("plus","新建",1447,24,54,()=>{creating=true;draft=new("新套牌",draft.Faction,[]);Editor();});
        ui.Tool("copy","复制套牌",1517,24,54,()=>{creating=true;draft=draft with{Name=draft.Name[..Math.Min(9,draft.Name.Length)]+"副本"};Editor();});
        for(int n=1;n<=2;n++) {
            int f=n;
            ui.Btn(Factions[f],1156+(n-1)*161,99,153,51,()=>{
                if(f==draft.Faction)return;
                draft=new(draft.Name,f,draft.Cards.Where(id=>book.Cards.GetValueOrDefault(id)?.Faction==0).ToList());
                group=-1;offset=0;Editor();
            },draft.Faction==f,19,icon:f==1?"sun":"moon");
        }
        ui.Tool("rotate-ccw","清空套牌",1506,97,54,()=>ui.Confirm("清空套牌？","清空",()=>{draft.Cards.Clear();Grid();}));
        Grid();
    }
    void Grid() {
        ui.HidePreview();int scroll=GodotObject.IsInstanceValid(library)?library!.ScrollVertical:0;
        if(grid!=null) {grid.Hide();grid.QueueFree();}
        grid=ui.Group(0,0,1600,900);
        var result=book.Cards.Values.Where(c=>draft.Allowed(c) && book.Owned(c.Id)>0 && (group<0||c.Faction==group) && (filter<0||Math.Min(7,c.Cost)==filter) &&
            (c.Name.Contains(term)||c.Text.Contains(term))).OrderBy(c=>c.Cost).ThenBy(c=>c.Id).ToList();
        foreach(var (label,f,k) in new[]{("全部",-1,0),("中立",0,1),(Factions[draft.Faction],draft.Faction,2)})
            ui.Btn(label,43+108*k,106,104,47,()=>{group=f;offset=0;Grid();},group==f,18,grid);
        ui.Btn("全费用",437,106,113,47,()=>{filter=-1;offset=0;Grid();},filter<0,18,grid);
        for(int i=0;i<=7;i++) {
            int k=i;float x=566+i*65;
            var b=ui.Hit(x,101,53,56,()=>{filter=k==filter?-1:k;offset=0;Grid();},grid);
            if(i==filter)ui.Shadow(0,0,53,56,b,true,Gold);
            ui.Art("UI/energy",0,0,53,56,b,i==filter?Colors.White:new Color("bdcfe0"));
            ui.Text(i==7?"7+":$"{i}",0,-1,53,56,22,Ivory,b,face:ui.digits,outline:4);
            b.MouseEntered+=()=>b.Modulate=new Color(1.3f,1.3f,1.3f);b.MouseExited+=()=>b.Modulate=Colors.White;
        }
        const int size=10;
        offset=Math.Clamp(offset,0,Math.Max(0,(result.Count-1)/size*size));
        foreach(var (c,k) in result.Skip(offset).Take(size).Select((c,k)=>(c,k))) {
            int count=draft.Cards.Count(id=>id==c.Id);
            var b=ui.Hit(52+211*(k%5),188+292*(k/5),183,259,()=>{
                if(draft.Add(c,book.Owned(c.Id))){ui.Sound("select");Grid();}
                else ui.Notify(count>=2?"同名牌最多两张":count>=book.Owned(c.Id)?"持有张数不足":"套牌已满");
            },grid);
            ui.Face(c,0,0,183,b,count);ui.Hover(b,c);
            if(book.Account!=null)ui.Text($"已用 {count} / {book.Owned(c.Id)}",0,258,183,30,16,Dim,b,face:ui.bold,outline:3);
        }
        if(result.Count==0)ui.Text("未找到卡牌",40,331,1030,100,30,Dim,grid,face:ui.bold,outline:3);
        var prev=ui.Tool("chevron-left","上一页",412,800,59,()=>{offset-=size;ui.Sound("nextpage");Grid();},grid);
        var next=ui.Tool("chevron-right","下一页",651,800,59,()=>{offset+=size;ui.Sound("nextpage");Grid();},grid);
        ui.Text($"{offset/size+1}  /  {Math.Max(1,(result.Count+size-1)/size)}",477,800,167,59,26,Ivory,grid,face:ui.digits,outline:3);
        Disable(prev,offset==0);Disable(next,offset+size>=result.Count);
        var costs=draft.Cards.Select(id=>book.Cards.GetValueOrDefault(id)).OfType<Card>().GroupBy(c=>Math.Min(c.Cost,7)).ToDictionary(g=>g.Key,g=>g.Count());
        for(int i=0;i<8;i++) {
            int n=costs.GetValueOrDefault(i);float h=54f*n/Math.Max(1,costs.Values.DefaultIfEmpty().Max());float x=1162+i*52;
            ui.RectAt(x,235-h,38,Math.Max(1,h),i==filter?Gold:Aqua,grid);
            if(n>0)ui.Text($"{n}",x,209-h,38,24,17,Ivory,grid,face:ui.digits);
            ui.Text(i==7?"7+":$"{i}",x,238,38,26,17,Dim,grid,face:ui.digits);
        }
        library=ui.Put(new ScrollContainer{HorizontalScrollMode=ScrollContainer.ScrollMode.Disabled},1154,277,419,447,grid);
        var list=new VBoxContainer{CustomMinimumSize=new(398,0)};library.AddChild(list);
        list.AddThemeConstantOverride("separation",3);
        foreach(var g in draft.Cards.GroupBy(x=>x).OrderBy(g=>book.Cards.GetValueOrDefault(g.Key)?.Cost??-1).ThenBy(g=>g.Key)) {
            var c=book.Cards.GetValueOrDefault(g.Key);
            var row=ui.Hit(0,0,398,44,()=>{draft.Cards.Remove(g.Key);ui.Sound("tab_in");Grid();},list);row.CustomMinimumSize=new(398,44);
            ui.Plate(0,0,398,44,Suit(c?.Faction??0),row,6,2);
            if(c!=null) {ui.Art($"Art/{c.Id}",48,2,40,40,row);ui.Hover(row,c);}
            ui.Stat("energy",c?.Cost??0,22,22,38,row);
            ui.Text(c?.Name??$"失效卡牌 {g.Key}",102,0,184,43,18,c!=null&&draft.Allowed(c)?Ivory:Coral,row,HorizontalAlignment.Left,ui.bold);
            ui.Text($"× {g.Count()}",291,0,52,44,18,Gold,row,face:ui.digits);ui.Icon("minus",357,11,22,row);
            row.MouseEntered+=()=>row.Modulate=new Color(1.28f,1.23f,1.17f);row.MouseExited+=()=>row.Modulate=Colors.White;
        }
        library.SetDeferred(ScrollContainer.PropertyName.ScrollVertical,scroll);
        bool valid=draft.Playable(book);
        ui.Note=ui.Text($"{(valid?"可用":"待调整")}     {draft.Cards.Count} / 30",1150,738,410,45,22,valid?Jade:Gold,grid,face:ui.bold);
        ui.Btn("保存套牌",1156,798,332,69,SaveDeck,true,23,grid,"check");
        var delete=ui.Tool("trash-2","删除套牌",1506,804,57,()=>ui.Confirm("删除当前套牌？","删除",()=>Store(book.Current,null)),grid);
        Disable(delete,creating||book.Decks.Count<=1);
    }
    void SaveDeck(){
        if(string.IsNullOrWhiteSpace(draft.Name)){ui.Notify("请填写名称");return;}
        Store(creating?null:book.Current,draft);
    }
}
