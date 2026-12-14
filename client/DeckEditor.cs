using Ember.Model;
using Godot;

namespace Ember;

public partial class Main
{
    Deck draft=null!;
    int filter=-1,group=-1,offset;
    string term="";
    Control? grid;
    ScrollContainer? library;
    bool creating;
    void Edit() {
        draft=decks[selected].Copy();creating=false;term="";group=-1;filter=-1;offset=0;Editor();
    }
    void Editor() {
        Screen("builder");grid=null;library=null;
        RectAt(0,0,1600,900,new Color("13102187"));
        Plate(1122,-24,495,950,Ink,cut:28,lip:10);
        Tool("arrow-left","返回",34,21,61,Home);
        Text("套牌构筑",115,15,260,70,40,Gold,align:HorizontalAlignment.Left,face:titleFont,outline:4);
        var search=Field(term,"搜索卡牌",723,25,349,53,24);
        search.TextChanged+=s=>{term=s.Trim();offset=0;Grid();};
        var name=Field(draft.Name,"套牌名称",1157,24,274,54,12);
        name.TextChanged+=s=>draft=draft with{Name=s};
        Tool("plus","新建",1447,24,54,()=>{creating=true;draft=new("新套牌",draft.Faction,[]);Editor();});
        Tool("copy","复制套牌",1517,24,54,()=>{creating=true;draft=draft with{Name=draft.Name[..Math.Min(9,draft.Name.Length)]+"副本"};Editor();});
        for(int n=1;n<=2;n++) {
            int f=n;
            Btn(Factions[f],1156+(n-1)*161,99,153,51,()=>{
                if(f==draft.Faction)return;
                draft=new(draft.Name,f,draft.Cards.Where(id=>cards.GetValueOrDefault(id)?.Faction==0).ToList());
                group=-1;offset=0;Editor();
            },draft.Faction==f,19,icon:f==1?"sun":"moon");
        }
        Tool("rotate-ccw","清空套牌",1506,97,54,()=>Confirm("清空套牌？","清空",()=>{draft.Cards.Clear();Grid();}));
        Grid();
    }
    void Grid() {
        HidePreview();int scroll=IsInstanceValid(library)?library!.ScrollVertical:0;
        if(grid!=null) {grid.Hide();grid.QueueFree();}
        grid=Group(0,0,1600,900);
        var result=cards.Values.Where(c=>draft.Allowed(c) && (group<0||c.Faction==group) && (filter<0||Math.Min(7,c.Cost)==filter) &&
            (c.Name.Contains(term)||c.Text.Contains(term))).OrderBy(c=>c.Cost).ThenBy(c=>c.Id).ToList();
        foreach(var (label,f,k) in new[]{("全部",-1,0),("中立",0,1),(Factions[draft.Faction],draft.Faction,2)})
            Btn(label,43+108*k,106,104,47,()=>{group=f;offset=0;Grid();},group==f,18,grid);
        Btn("全费用",437,106,113,47,()=>{filter=-1;offset=0;Grid();},filter<0,18,grid);
        for(int i=0;i<=7;i++) {
            int k=i;float x=566+i*65;
            var b=Hit(x,101,53,56,()=>{filter=k==filter?-1:k;offset=0;Grid();},grid);
            if(i==filter)Shadow(0,0,53,56,b,true,Gold);
            Art("UI/energy",0,0,53,56,b,i==filter?Colors.White:new Color("bdcfe0"));
            Text(i==7?"7+":$"{i}",0,-1,53,56,22,Ivory,b,face:digits,outline:4);
            b.MouseEntered+=()=>b.Modulate=new Color(1.3f,1.3f,1.3f);b.MouseExited+=()=>b.Modulate=Colors.White;
        }
        const int size=10;
        offset=Math.Clamp(offset,0,Math.Max(0,(result.Count-1)/size*size));
        foreach(var (c,k) in result.Skip(offset).Take(size).Select((c,k)=>(c,k))) {
            int count=draft.Cards.Count(id=>id==c.Id);
            var b=Hit(52+211*(k%5),188+292*(k/5),183,259,()=>{
                if(draft.Add(c)){Sound("select");Grid();}else Notify(count>=2?"同名牌最多两张":"套牌已满");
            },grid);
            Face(c,0,0,183,b,count);Hover(b,c);
        }
        if(result.Count==0)Text("未找到卡牌",40,331,1030,100,30,Dim,grid,face:bold,outline:3);
        var prev=Tool("chevron-left","上一页",412,800,59,()=>{offset-=size;Sound("nextpage");Grid();},grid);
        var next=Tool("chevron-right","下一页",651,800,59,()=>{offset+=size;Sound("nextpage");Grid();},grid);
        Text($"{offset/size+1}  /  {Math.Max(1,(result.Count+size-1)/size)}",477,800,167,59,26,Ivory,grid,face:digits,outline:3);
        Disable(prev,offset==0);Disable(next,offset+size>=result.Count);
        var costs=draft.Cards.Select(id=>cards.GetValueOrDefault(id)).OfType<Card>().GroupBy(c=>Math.Min(c.Cost,7)).ToDictionary(g=>g.Key,g=>g.Count());
        for(int i=0;i<8;i++) {
            int n=costs.GetValueOrDefault(i);float h=54f*n/Math.Max(1,costs.Values.DefaultIfEmpty().Max());float x=1162+i*52;
            RectAt(x,235-h,38,Math.Max(1,h),i==filter?Gold:Aqua,grid);
            if(n>0)Text($"{n}",x,209-h,38,24,17,Ivory,grid,face:digits);
            Text(i==7?"7+":$"{i}",x,238,38,26,17,Dim,grid,face:digits);
        }
        library=Put(new ScrollContainer{HorizontalScrollMode=ScrollContainer.ScrollMode.Disabled},1154,277,419,447,grid);
        var list=new VBoxContainer{CustomMinimumSize=new(398,0)};library.AddChild(list);
        list.AddThemeConstantOverride("separation",3);
        foreach(var g in draft.Cards.GroupBy(x=>x).OrderBy(g=>cards.GetValueOrDefault(g.Key)?.Cost??-1).ThenBy(g=>g.Key)) {
            var c=cards.GetValueOrDefault(g.Key);
            var row=Hit(0,0,398,44,()=>{draft.Cards.Remove(g.Key);Sound("tab_in");Grid();},list);row.CustomMinimumSize=new(398,44);
            Plate(0,0,398,44,Suit(c?.Faction??0),row,6,2);
            if(c!=null) {Art($"Art/{c.Id}",48,2,40,40,row);Hover(row,c);}
            Stat("energy",c?.Cost??0,22,22,38,row);
            Text(c?.Name??$"失效卡牌 {g.Key}",102,0,184,43,18,c!=null&&draft.Allowed(c)?Ivory:Coral,row,HorizontalAlignment.Left,bold);
            Text($"× {g.Count()}",291,0,52,44,18,Gold,row,face:digits);Icon("minus",357,11,22,row);
            row.MouseEntered+=()=>row.Modulate=new Color(1.28f,1.23f,1.17f);row.MouseExited+=()=>row.Modulate=Colors.White;
        }
        library.SetDeferred(ScrollContainer.PropertyName.ScrollVertical,scroll);
        bool valid=draft.Valid(cards);
        note=Text($"{(valid?"可用":"待调整")}     {draft.Cards.Count} / 30",1150,738,410,45,22,valid?Jade:Gold,grid,face:bold);
        Btn("保存套牌",1156,798,332,69,SaveDeck,true,23,grid,"check");
        var delete=Tool("trash-2","删除套牌",1506,804,57,()=>Confirm("删除当前套牌？","删除",()=>{
            var copy=decks.ToList();copy.RemoveAt(selected);Store(copy,0);
        }),grid);
        Disable(delete,creating||decks.Count<=1);
    }
    void SaveDeck(){
        if(string.IsNullOrWhiteSpace(draft.Name)){Notify("请填写名称");return;}
        var copy=decks.ToList();int index=creating?copy.Count:selected;
        if(creating)copy.Add(draft);else copy[index]=draft;
        Store(copy,index);
    }
    void Store(List<Deck> items,int index){
        try{DeckStore.Save(deckPath,items);decks=items;selected=index;Home();}
        catch(Exception e) when(e is IOException or UnauthorizedAccessException){Notify("保存失败，请检查目录权限");}
    }
}
