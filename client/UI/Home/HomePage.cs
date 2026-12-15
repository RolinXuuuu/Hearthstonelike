using Ember.Model;
using Ember.Precheck;
using Godot;
using static Ember.UI.UiSkin;

namespace Ember.UI;

internal interface IPlayerMenu
{
    void Menu();
    void Cards(bool shop);
    void History();
}

internal sealed class HomePage(UiSkin ui, DeckBook book, Action Edit, Action RoomOptions, Action Settings, Action startBot,IPlayerMenu player)
{
    public void Show() {
        ui.Screen("home");var deck=book.Current;bool sun=deck.Faction==1;
        var hero=ui.Art(sun?"World/dawn":"World/tide",sun?-65:-109,sun?-115:-63,sun?1016:1046,sun?1278:1180);
        hero.PivotOffset=new(hero.Size.X*.5f,hero.Size.Y*.5f);
        var breathe=hero.CreateTween().SetLoops().SetTrans(Tween.TransitionType.Sine).SetEase(Tween.EaseType.InOut);
        breathe.TweenProperty(hero,"position:y",hero.Position.Y-10,3.6);breathe.TweenProperty(hero,"position:y",hero.Position.Y,3.6);
        var title=ui.Text("星潮纪",807,74,694,176,125,Gold,face:ui.titleFont,outline:14);
        title.AddThemeConstantOverride("shadow_offset_y",9);
        ui.Text("EMBERFALL",904,232,500,52,30,Ivory,face:ui.digits,outline:6);
        ui.Tool("settings","设置",1502,32,61,Settings);
        if(book.Account is {} p) {
            var profile=ui.Hit(34,26,252,76,player.Menu);
            profile.TooltipText="玩家档案";
            ui.Plate(0,0,252,76,Ink,profile,15,4);
            ui.Plate(9,6,64,64,Ink,profile,0,3,true,Gold,$"Art/{deck.Faction}");
            ui.Text(p.Username,83,6,157,33,19,Ivory,profile,HorizontalAlignment.Left,ui.bold);
            ui.Text($"{p.Gold} 金币",83,39,157,30,17,Gold,profile,HorizontalAlignment.Left);
        } else ui.Btn("登录 / 注册",36,32,244,61,player.Menu,true,22,icon:"log-in");
        ui.Btn("卡牌收藏",303,32,174,61,()=>player.Cards(false),false,20,icon:"layers");
        ui.Btn("商城",491,32,134,61,()=>player.Cards(true),false,20,icon:"sparkles");
        ui.Btn("对局记录",639,32,174,61,player.History,false,20,icon:"hourglass");
        var picker=ui.Hit(948,343,415,116,Edit);picker.TooltipText="编辑套牌";
        ui.Shadow(0,0,415,116,picker);ui.Plate(0,0,415,116,Ink,picker,24,6);
        ui.Art(sun?"UI/sun":"UI/moon",8,5,106,106,picker);
        ui.Text(deck.Name,122,14,265,44,Math.Min(26,246/Math.Max(1,deck.Name.Length)),Ivory,picker,HorizontalAlignment.Left,ui.bold);
        ui.Text($"{Factions[deck.Faction]} · {deck.Cards.Count} / 30",122,60,216,37,19,Gold,picker,HorizontalAlignment.Left);
        ui.Icon("pencil",354,63,22,picker,Dim);
        ui.Tool("chevron-left","上一套",861,369,63,()=>Cycle(-1));ui.Tool("chevron-right","下一套",1387,369,63,()=>Cycle(1));
        ui.Btn("挑战陪练",933,497,446,92,startBot,true,32,icon:"swords");
        ui.Btn("好友对战",933,610,446,78,RoomOptions,false,27,icon:"users");
        ui.Btn("套牌构筑",933,706,446,78,Edit,false,27,icon:"book-open");
        ui.Note=ui.Text(deck.Playable(book)?"":"套牌不完整，请先编辑",833,803,646,47,21,Coral,face:ui.bold,outline:4);
        ui.Art(sun?"UI/solar":"UI/lunar",0,748,158,123);
        ui.Text(Leaders[deck.Faction],176,745,235,83,52,Ivory,align:HorizontalAlignment.Left,face:ui.titleFont,outline:8);
        ui.Text(Factions[deck.Faction],181,812,235,43,22,Gold,align:HorizontalAlignment.Left,face:ui.bold,outline:5);
    }
    void Cycle(int n){book.Cycle(n);ui.Sound("nextpage");Show();}
}
