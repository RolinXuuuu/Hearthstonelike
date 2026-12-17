using static Ember.Presentation.Palette;
using Ember.Model;
using Ember.Precheck;
using Godot;

namespace Ember.UI;

internal interface IPlayerMenu
{
    void Menu();
    void Cards(bool shop);
    void History();
}

internal sealed class HomePage(UiCanvas ui,UiPages pages,CardRenderer prints,CardInspector inspector,DeckBook book, Action Edit, Action RoomOptions, Action Settings, Action startBot,IPlayerMenu player)
{
    public void Show() {
        pages.Screen("home");
        var desk=new MechanicalDesk(ui,prints,inspector);
        var brand=ui.Text("HEARTHSTONELIKE",486,18,382,68,32,Gold,face:ui.Fonts.Digits,outline:5);
        brand.AddThemeConstantOverride("shadow_offset_y",4);
        if(book.Account is {} p) {
            var profile=desk.Key("Profile",157,56,243,64,player.Menu,tip:"玩家档案");
            var face=profile.GetChild<Control>(0);
            ui.Icon("users",22,18,28,face);
            ui.Text(p.Username,56,4,167,31,17,Ivory,face,HorizontalAlignment.Left,ui.Fonts.Bold);
            ui.Text($"{p.Gold} 金币",56,29,167,30,16,Gold,face,HorizontalAlignment.Left);
        } else desk.Key("Profile",157,56,243,64,player.Menu,"登录 / 注册","log-in",21);
        desk.Key("FolioKey",1144,55,123,59,()=>player.Cards(false),"收藏","layers",18,"卡牌收藏");
        desk.Key("Shop",1284,55,123,59,()=>player.Cards(true),"商城","sparkles",18);
        desk.Key("History",1424,55,123,59,player.History,"战绩","hourglass",18,"对局记录");
        desk.Key("Settings",1542,55,64,64,Settings,icon:"settings",font:25,tip:"设置");
        var bezel=ui.Hit(164,182,570,439);
        var persona=desk.Key("Persona",449,677,382,91,Edit,tip:"职业技能");
        inspector.BindInspection(persona,()=>book.Cards[book.Roster.Heroes[book.Current.Faction].Power.Id]);
        var hero=ui.Text("",28,9,326,43,28,Ivory,persona.GetChild<Control>(0),face:ui.Fonts.Bold,outline:3);
        var skill=ui.Text("",32,47,318,32,18,Gold,persona.GetChild<Control>(0),face:ui.Fonts.Bold,outline:2);
        var picker=desk.Key("Deck",1148,468,430,88,Edit,tip:"编辑套牌");
        var name=ui.Text("",44,8,342,42,27,Ivory,picker.GetChild<Control>(0),face:ui.Fonts.Bold,outline:3);
        var count=ui.Text("",44,45,342,32,18,Gold,picker.GetChild<Control>(0),face:ui.Fonts.Bold,outline:2);
        desk.Key("Practice",1148,600,423,96,startBot,"挑战陪练","swords",32);
        desk.Key("Invite",1020,733,224,83,RoomOptions,"好友对战","users",23);
        desk.Key("Edit",1276,733,224,83,Edit,"套牌构筑","book-open",23);
        pages.Note=ui.Text("",814,810,668,51,21,Coral,face:ui.Fonts.Bold,outline:4);
        void Cycle(int step) {
            if(step!=0){book.Cycle(step);ui.Sound("nextpage");}
            var deck=book.Current;var leader=book.Roster.Heroes[deck.Faction];
            hero.Text=$"{leader.Hero}   ·   {leader.Name}";
            var power=book.Cards[leader.Power.Id];
            skill.Text=$"{power.Name}    {power.Cost} 费";
            persona.TooltipText=power.Text;
            name.Text=deck.Name;
            name.AddThemeFontSizeOverride("font_size",Math.Min(27,322/Math.Max(1,deck.Name.Length)));
            count.Text=$"{leader.Name}    ·    {deck.Cards.Count} / 30";
            pages.Notify(deck.EntryIssue(book)??"");
            desk.SetDeck(book,step,Edit);
        }
        desk.Key("Previous",112,448,91,91,()=>Cycle(-1),icon:"chevron-left",font:39,tip:"上一套");
        desk.Key("Next",786,448,91,91,()=>Cycle(1),icon:"chevron-right",font:39,tip:"下一套");
        Vector2? grab=null;
        bezel.GuiInput+=e=>{
            if(e is not InputEventMouseButton b)return;
            if(b.Pressed && b.ButtonIndex is MouseButton.WheelUp or MouseButton.WheelDown)
                Cycle(b.ButtonIndex==MouseButton.WheelUp?-1:1);
            if(b.ButtonIndex!=MouseButton.Left)return;
            if(b.Pressed)grab=b.Position;
            else if(grab is {} start) {
                grab=null;
                var delta=b.Position-start;
                if(delta.Length()<9)Cycle(1);
                else if(Math.Abs(delta.X)>42)Cycle(delta.X<0?1:-1);
            }
        };
        Cycle(0);
    }
}
