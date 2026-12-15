using Ember.Model;
using Ember.Network;
using Ember.UI;
using Ember.Wire;
using Godot;
using System.Net.Http;
using System.Text.Json;

namespace Ember;

internal sealed class PlayerHub : IPlayerMenu, IDisposable
{
    readonly PlayerApi api=new();
    readonly UiSkin ui;
    readonly DeckBook book;
    readonly SettingsDialog settings;
    readonly Action home;
    readonly AccountDialog account;
    readonly CollectionPage collection;
    readonly HistoryPage history;
    bool disposed;
    public bool Busy {get;private set;}

    public PlayerHub(UiSkin ui,DeckBook book,SettingsDialog settings,Action home) {
        this.ui=ui;this.book=book;this.settings=settings;this.home=home;
        account=new(ui);
        collection=new(ui,book,home,Purchase);
        history=new(ui,home,Matches);
    }

    public void Menu() {
        if(book.Account is not {} p) {Require();return;}
        account.Show(p,()=>Request(api.Refresh,updated=>{book.ApplyProfile(updated);home();ui.Notify("存档已同步");}),
            ()=>Request(api.Logout,_=>Leave(),_=>Leave("已退出本机，暂时无法撤销远程会话")));
    }
    public void Cards(bool shop)=>Require(()=>collection.Open(shop));
    public void History()=>Require(()=>Matches("",0));
    void Matches(string cursor,int page)=>Request(()=>api.History(cursor),data=>history.Show(data,page));

    void Require(Action? open=null) {
        if(book.Account!=null){open?.Invoke();return;}
        account.SignIn((name,password,register,note)=>Request(()=>api.Login(settings.Player,name,password,register),p=>{
            book.ApplyProfile(p);
            home();open?.Invoke();
        },error=>note.Text=Message(error)));
    }
    void Leave(string text="") {
        api.Forget();book.UseLocal();home();ui.Notify(text);
    }
    void Purchase(int id,int target) {
        int before=book.Account!.Owned.Values.Sum();
        Request(()=>api.Purchase(id,target),p=>{
            book.ApplyProfile(p);collection.Draw();ui.Sound("select");
            ui.Notify(id==0?$"已补齐 {p.Owned.Values.Sum()-before} 张卡牌":$"{book.Cards[id].Name}   ·   已收集 {book.Owned(id)} / {book.Cards[id].Limit}");
        },dimScreen:false);
    }
    public void Save(Deck? original,Deck? draft) {
        Request(()=>api.Save(original,draft),p=>{
            book.ApplyProfile(p,original?.Id??p.Decks[^1].Id);home();
        },error=>{
            if(error is PlayerError{Code:"REVISION"} && draft!=null)
                ui.Confirm("套牌已更新，另存为副本？","另存",()=>Save(null,draft));
            else ui.Notify(Message(error));
        });
    }
    public void Enter(Op op,string room,Action<string> enter) {
        if(book.Account==null){enter("");return;}
        if(!PlayerApi.Secure(settings.Endpoint,true)){ui.Notify("远程对战请使用 wss:// 地址");return;}
        Request(()=>api.Ticket(op,room,book.Current),enter);
    }

    static string Message(Exception e)=>e is PlayerError error ? error.Code switch {
        "USERNAME"=>"账号限 3 至 16 个字母、汉字、数字、下划线或短横线",
        "PASSWORD"=>"密码须为 8 至 128 个字符",
        "CREDENTIALS"=>"账号或密码有误", "TAKEN"=>"账号已注册", "BUSY"=>"请求过多，请稍后再试",
        "DECK"=>"套牌格式有误", "NOT_OWNED"=>"持有卡牌不足，请先前往商城", "LIMIT"=>"最多保存 50 套牌",
        "GOLD"=>"金币不足", "REVISION"=>"套牌已变更，请同步存档","LAST_DECK"=>"请保留至少一副套牌",
        "URL"=>"请检查数据服地址，远程登录须使用 HTTPS",_=>"请求失败，请稍后再试"
    }:"数据服连接失败，请检查设置";

    async void Request<T>(Func<Task<T>> send,Action<T> success,Action<Exception>? failure=null,bool dimScreen=true) {
        if(Busy || disposed)return;
        Busy=true;
        var block=ui.RectAt(0,0,1600,900,dimScreen?new Color("10091842"):Colors.Transparent);
        block.MouseFilter=Control.MouseFilterEnum.Stop;block.ZIndex=100;
        block.MouseDefaultCursorShape=Control.CursorShape.Wait;
        T value;
        try {value=await send();}
        catch(Exception ex) when(ex is PlayerError or HttpRequestException or TaskCanceledException or JsonException) {
            if(disposed)return;
            if(ex is PlayerError{Code:"SESSION"})Leave("会话已过期，请重新登录");
            else if(failure!=null)failure(ex);
            else ui.Notify(Message(ex));
            return;
        } finally {
            Busy=false;
            if(!disposed && GodotObject.IsInstanceValid(block))block.QueueFree();
        }
        if(!disposed)success(value);
    }
    public void Dispose(){disposed=true;api.Dispose();}
}
