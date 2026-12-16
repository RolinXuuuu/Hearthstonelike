using Ember.Model;
using Ember.Precheck;
using Godot;
using static Ember.UI.UiSkin;

namespace Ember.UI;

internal sealed class DeckEditor(UiSkin ui,DeckBook book,Action Home,Action<Deck?,Deck?> Store)
{
    Deck draft=null!;
    BinderyScene bench=null!;
    int offset;
    CardQuery query=new(Live:true);
    LineEdit search=null!;
    Control? grid;
    ScrollContainer? library;
    bool creating;
    void Filter(CardQuery next){query=next;offset=0;Grid();}
    public void Edit() {
        draft=book.Current.Copy();creating=false;query=new(Live:true);offset=0;Editor();
    }
    void Editor() {
        ui.Screen("builder");grid=null;library=null;
        bench=new BinderyScene(ui,draft.Faction,()=>ChooseClass(false));
        ui.Tool("arrow-left","返回",34,21,61,Home);
        ui.Text("套牌构筑",115,15,174,70,37,Gold,align:HorizontalAlignment.Left,face:ui.titleFont,outline:4);
        search=ui.Field(query.Text,"搜索卡牌",723,25,349,53,24);
        search.TextChanged+=s=>Filter(query with{Text=s.Trim()});
        var name=ui.Field(draft.Name,"套牌名称",1157,24,274,54,12);
        name.TextChanged+=s=>draft=draft with{Name=s};
        ui.Tool("plus","新建",1447,24,54,()=>ChooseClass(true));
        ui.Tool("copy","复制套牌",1517,24,54,()=>{creating=true;draft=draft with{Name=draft.Name[..Math.Min(9,draft.Name.Length)]+"副本"};Editor();});
        var hero=book.Roster.Heroes[draft.Faction];
        var change=ui.Btn($"{hero.Name}   ·   {hero.Hero}",1156,99,332,51,()=>ChooseClass(false),true,19,icon:"shuffle");
        change.TooltipText=$"切换职业\n{hero.Power.Name}  {hero.Power.Cost} 费\n{hero.Power.Text}";
        ui.Tool("rotate-ccw","清空套牌",1506,97,54,()=>ui.Confirm("清空套牌？","清空",()=>{draft.Cards.Clear();Grid();}));
        ui.Btn("套牌码",48,803,168,54,Share,false,19,icon:"layers").Name="DeckCode";
        Grid();
    }
    void Share() {
        var panel=ui.Dialog("套牌码",882,661);
        string code=DeckCode.Encode(draft);
        ui.Text(draft.Name,54,97,510,54,23,Ivory,panel,HorizontalAlignment.Left,ui.bold,2);
        var note=ui.Text("",50,499,782,41,19,Gold,panel,face:ui.bold);
        ui.Btn("复制当前套牌码",566,95,258,55,()=>{
            DisplayServer.ClipboardSet(code);note.Text="已复制套牌码";
        },false,19,panel,"copy");
        var field=ui.Field("","粘贴套牌码",55,170,620,54,DeckCode.MaxLength+17,panel);
        field.Alignment=HorizontalAlignment.Left;
        var preview=ui.Group(53,244,776,248,panel);
        Deck? next=null;
        var accept=ui.Btn("导入为新套牌",457,554,325,66,()=>{
            if(next==null)return;
            draft=next;creating=true;query=new(Live:draft.Cards.All(id=>book.Cards[id].Implemented)?true:null);
            offset=0;ui.CloseModal();Editor();
        },true,22,panel,"check");
        ui.Btn("取消",100,554,325,66,ui.CloseModal,false,22,panel);
        void Read(string text) {
            preview.Hide();preview.QueueFree();preview=ui.Group(53,244,776,248,panel);
            next=null;
            var issue=string.IsNullOrWhiteSpace(text)?"":DeckCode.Import(text,book,out next);
            Disable(accept,next==null);
            if(next==null){note.Text=issue??"";return;}
            var deck=next;
            ui.Cameo(deck.Faction,10,60,111,preview);
            ui.Text(Factions[deck.Faction],0,173,138,40,22,Gold,preview,face:ui.bold);
            var scroll=ui.Put(new ScrollContainer{HorizontalScrollMode=ScrollContainer.ScrollMode.Disabled},151,4,625,238,preview);
            var list=new VBoxContainer{CustomMinimumSize=new(597,0)};scroll.AddChild(list);
            foreach(var g in deck.Cards.GroupBy(id=>id).OrderBy(g=>book.Cards[g.Key].Cost).ThenBy(g=>g.Key)) {
                var c=book.Cards[g.Key];var row=ui.Group(0,0,597,43,list);row.CustomMinimumSize=new(597,43);
                ui.Plate(0,0,597,43,Suit(c.Faction),row,6,2);
                ui.Stat("energy",c.Cost,27,21,36,row);ui.Art($"Art/{c.Id}",58,2,39,39,row);
                ui.Text(c.Name,113,0,370,43,19,c.Implemented?Ivory:Coral,row,HorizontalAlignment.Left,ui.bold);
                ui.Text($"× {g.Count()}",490,0,90,43,19,Gold,row,face:ui.digits);
            }
            note.Text=$"{deck.Cards.Count} / 30     ·     {deck.EntryIssue(book)??"可用"}";
        }
        ui.Btn("粘贴",692,170,133,54,()=>{
            string raw=DisplayServer.ClipboardGet();
            field.Text=raw.Length>field.MaxLength?"":raw;Read(raw);
        },false,19,panel);
        field.TextChanged+=Read;Read("");field.GrabFocus();
    }
    void ChooseClass(bool newDeck) {
        var frame=ui.Dialog(newDeck?"新建套牌":"切换职业",1232,750);
        int i=0;
        foreach(var hero in book.Roster.Heroes.Values) {
            int rowSize=Math.Min(4,book.Roster.Heroes.Count-(i/4)*4);
            float x=(1232-(rowSize*268-14))/2f+(i%4)*268, y=112+(i/4)*187;
            i++;
            var pick=ui.Hit(x,y,254,171,()=>{
                ui.CloseModal();
                if(!newDeck && draft.Faction==hero.Id)return;
                var next=newDeck?new Deck("新套牌",hero.Id,[]):draft.ChangeClass(hero.Id,book);
                void Switch(){
                    draft=next;creating|=newDeck;query=new(Live:true);offset=0;Editor();
                }
                int removed=draft.Cards.Count-next.Cards.Count;
                if(!newDeck && removed>0)ui.Confirm($"移除 {removed} 张职业牌？","切换",Switch);
                else Switch();
            },frame);
            var accent=Accent(hero.Id);
            ui.Plate(0,0,254,171,Suit(hero.Id),pick,12,4,false,draft.Faction==hero.Id?Gold:accent);
            ui.Cameo(hero.Id,13,12,78,pick);
            ui.Text(hero.Name,98,10,103,37,22,Ivory,pick,HorizontalAlignment.Left,ui.bold,2);
            ui.Text(hero.Hero,192,10,49,37,17,accent.Lerp(Ivory,.42f),pick,HorizontalAlignment.Right,ui.bold,2);
            ui.Stat("energy",hero.Power.Cost,111,67,30,pick);
            ui.Text(hero.Power.Name,134,47,108,40,18,Gold,pick,HorizontalAlignment.Left,ui.bold,2);
            ui.RectAt(16,95,222,2,accent,pick);
            var desc=ui.Text(hero.Power.Text,16,98,222,60,16,Ivory,pick,HorizontalAlignment.Left);
            desc.AutowrapMode=TextServer.AutowrapMode.Arbitrary;
            pick.MouseEntered+=()=>pick.Modulate=new Color(1.3f,1.3f,1.3f);
            pick.MouseExited+=()=>pick.Modulate=Colors.White;
        }
    }
    void Grid(int changed=0) {
        ui.HidePreview();int scroll=GodotObject.IsInstanceValid(library)?library!.ScrollVertical:0;
        if(grid!=null) {grid.Hide();grid.QueueFree();}
        grid=ui.Group(0,0,1600,900);
        var drag=DeckDrag.Attach(ui,grid);
        ui.Btn("实战牌",396,25,138,53,()=>Filter(query with{Live=true}),query.Live==true,19,grid);
        ui.Btn("全卡池",537,25,138,53,()=>Filter(query with{Live=null}),query.Live==null,19,grid);
        var pool=book.Cards.Values.Where(c=>draft.Allowed(c) && book.Owned(c.Id)>0).ToList();
        var result=pool.Where(query.Matches).OrderBy(c=>c.Cost).ThenBy(c=>c.Id).ToList();
        int filter=query.Cost,extra=query.ExtraCount+(query.Live==false?1:0);
        ui.Btn(extra==0?"筛选":$"筛选 · {extra}",762,803,146,54,()=>CardFilters.Show(ui,query,q=>pool.Count(q.Matches),Filter),extra>0,19,grid,"search");
        ui.Text($"{result.Count} 种",229,801,153,58,19,Ivory,grid,face:ui.bold,outline:3);
        ui.Tool("rotate-ccw","清除筛选",977,803,54,()=>{search.Text="";Filter(new(Live:true));},grid);
        foreach(var (label,f,k) in new[]{("全部",-1,0),("中立",0,1),(Factions[draft.Faction],draft.Faction,2)})
            ui.Btn(label,43+108*k,106,104,47,()=>Filter(query with{Group=f}),query.Group==f,18,grid);
        ui.Btn("全费用",437,106,113,47,()=>Filter(query with{Cost=-1}),filter<0,18,grid);
        for(int i=0;i<=7;i++) {
            int k=i;float x=566+i*65;
            var b=ui.Hit(x,101,53,56,()=>Filter(query with{Cost=k==filter?-1:k}),grid);
            if(i==filter)ui.Shadow(0,0,53,56,b,true,Gold);
            ui.Art("UI/energy",0,0,53,56,b,i==filter?Colors.White:new Color("bdcfe0"));
            ui.Text(i==7?"7+":$"{i}",0,-1,53,56,22,Ivory,b,face:ui.digits,outline:4);
            b.MouseEntered+=()=>b.Modulate=new Color(1.3f,1.3f,1.3f);b.MouseExited+=()=>b.Modulate=Colors.White;
        }
        const int size=10;
        offset=Math.Clamp(offset,0,Math.Max(0,(result.Count-1)/size*size));
        var visible=result.Skip(offset).Take(size).ToArray();
        bench.Page(visible);
        foreach(var (c,k) in visible.Select((c,k)=>(c,k))) {
            int count=draft.Cards.Count(id=>id==c.Id);
            var b=ui.Hit(52+211*(k%5),188+292*(k/5),183,259,parent:grid);
            b.Name=$"Library{c.Id}";
            drag.Bind(b,c,false,()=>draft.AddError(c,book),()=>{
                if(draft.Add(c,book)){ui.Sound("select");Grid(c.Id);}
                else ui.Notify(draft.AddError(c,book)!);
            });
            bench.Bind(b,c.Id);ui.Hover(b,c);
            if(count>0 || book.Account!=null) {
                int owned=book.Owned(c.Id);
                var tint=count==owned?Jade:count==0?Dim:Gold;
                string tally=book.Account==null?$"×{count}":$"{count}/{owned}";
                ui.Plate(131,-3,52,32,Ink,b,7,3,false,tint);
                ui.Text(tally,131,-3,52,32,17,tint,b,face:ui.digits,outline:2);
            }
            if(!c.Implemented) {
                ui.Plate(40,78,103,32,Ink,b,5,2,false,Brass);
                ui.Text("仅供构筑",40,78,103,32,17,Gold,b,face:ui.bold);
            }
        }
        if(result.Count==0) {
            ui.Plate(334,368,460,130,Ink,grid,23,5);
            ui.Text("未找到卡牌",340,376,448,49,26,Ivory,grid,face:ui.bold,outline:3);
            ui.Btn("清除筛选",475,430,178,51,()=>{search.Text="";Filter(new(Live:true));},true,19,grid,"rotate-ccw");
        }
        var prev=bench.Wheel(grid,-1,()=>{offset-=size;Grid();});
        var next=bench.Wheel(grid,1,()=>{offset+=size;Grid();});
        ui.Text($"{offset/size+1}  /  {Math.Max(1,(result.Count+size-1)/size)}",477,800,167,59,26,Ivory,grid,face:ui.digits,outline:3);
        Disable(prev,offset==0);Disable(next,offset+size>=result.Count);
        var costs=draft.Cards.Select(id=>book.Cards.GetValueOrDefault(id)).OfType<Card>().GroupBy(c=>Math.Min(c.Cost,7)).ToDictionary(g=>g.Key,g=>g.Count());
        for(int i=0;i<8;i++) {
            int n=costs.GetValueOrDefault(i);float h=54f*n/Math.Max(1,costs.Values.DefaultIfEmpty().Max());float x=1162+i*52;
            bench.Fill(i,h/54,i==filter);
            int cost=i;
            var column=ui.Hit(x-4,156,46,105,()=>Filter(query with{Cost=filter==cost?-1:cost}),grid);
            column.TooltipText=$"{(i==7?"7+":i.ToString())} 费   ·   {n} 张";
            if(n>0)ui.Text($"{n}",x,209-h,38,24,17,Ivory,grid,face:ui.digits,outline:2);
            ui.Text(i==7?"7+":$"{i}",x,238,38,26,17,Dim,grid,face:ui.digits);
        }
        library=ui.Put(new ScrollContainer{HorizontalScrollMode=ScrollContainer.ScrollMode.Disabled},1154,277,419,447,grid);
        library.Name="DeckList";
        var list=new VBoxContainer{CustomMinimumSize=new(398,0)};library.AddChild(list);
        list.AddThemeConstantOverride("separation",3);
        foreach(var g in draft.Cards.GroupBy(x=>x).OrderBy(g=>book.Cards.GetValueOrDefault(g.Key)?.Cost??-1).ThenBy(g=>g.Key)) {
            var c=book.Cards.GetValueOrDefault(g.Key);
            void Remove(){if(draft.Cards.Remove(g.Key)){ui.Sound("tab_in");Grid(g.Key);}}
            var row=ui.Hit(0,0,398,44,parent:list);row.CustomMinimumSize=new(398,44);
            row.Name=$"DeckRow{g.Key}";
            if(c==null)row.Pressed+=Remove;
            else drag.Bind(row,c,true,()=>null,Remove);
            ui.Plate(0,0,398,44,Suit(c?.Faction??0),row,6,2);
            if(c!=null) {ui.Art($"Art/{c.Id}",48,2,40,40,row);ui.Hover(row,c);}
            ui.Stat("energy",c?.Cost??0,22,22,38,row);
            string title=c?.Name??$"失效卡牌 {g.Key}";
            int font=18;
            while(font>12 && ui.bold.GetStringSize(title,fontSize:font).X>195)font--;
            ui.Text(title,95,0,196,43,font,c!=null&&c.Implemented&&draft.Allowed(c)?Ivory:Coral,row,HorizontalAlignment.Left,ui.bold).Name="CardTitle";
            ui.Text($"× {g.Count()}",291,0,52,44,18,Gold,row,face:ui.digits);ui.Icon("minus",357,11,22,row);
            row.MouseEntered+=()=>row.Modulate=new Color(1.28f,1.23f,1.17f);row.MouseExited+=()=>row.Modulate=Colors.White;
            if(g.Key==changed) {
                var flash=ui.RectAt(0,0,398,44,new Color(Gold,.48f),row);
                flash.CreateTween().TweenProperty(flash,"modulate:a",0,.36);
            }
        }
        library.SetDeferred(ScrollContainer.PropertyName.ScrollVertical,scroll);
        bool valid=draft.Playable(book);
        var status=draft.Cards.Count==30 && !valid?draft.EntryIssue(book)!:$"{(valid?"可用":"待调整")}     {draft.Cards.Count} / 30";
        ui.Note=ui.Text(status,1150,738,410,45,status.Length>18?17:22,valid?Jade:Gold,grid,face:ui.bold);
        ui.Btn("保存套牌",1156,798,332,69,SaveDeck,true,23,grid,"check");
        var delete=ui.Tool("trash-2","删除套牌",1506,804,57,()=>ui.Confirm("删除当前套牌？","删除",()=>Store(book.Current,null)),grid);
        Disable(delete,creating||book.Decks.Count<=1);
    }
    void SaveDeck(){
        if(string.IsNullOrWhiteSpace(draft.Name)){ui.Notify("请填写名称");return;}
        if(!book.Roster.Valid(draft.Faction,draft.Cards,false)){ui.Notify("请检查职业和符文限制");return;}
        Store(creating?null:book.Current,draft);
    }
}
