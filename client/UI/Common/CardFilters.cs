using Ember.Model;
using Godot;
using static Ember.UI.UiSkin;

namespace Ember.UI;

internal static class CardFilters
{
    static readonly (string key,string text)[] Races=[("BEAST","野兽"),("DEMON","恶魔"),("DRAENEI","德莱尼"),
        ("DRAGON","龙"),("ELEMENTAL","元素"),("MECHANICAL","机械"),("MURLOC","鱼人"),("NAGA","纳迦"),
        ("PIRATE","海盗"),("QUILBOAR","野猪人"),("TOTEM","图腾"),("UNDEAD","亡灵")];
    static readonly (string key,string text)[] Schools=[("ARCANE","奥术"),("FEL","邪能"),("FIRE","火焰"),
        ("FROST","冰霜"),("HOLY","神圣"),("NATURE","自然"),("SHADOW","暗影")];
    public static string Race(string key)=>Races.FirstOrDefault(v=>v.key==key).text??"随从";
    public static string? School(string key)=>Schools.FirstOrDefault(v=>v.key==key).text;

    public static void Show(UiSkin ui,CardQuery initial,Func<CardQuery,int> count,Action<CardQuery> apply) {
        var frame=ui.Dialog("筛选卡牌",1140,724);
        var value=initial;
        var rows=new List<Action>();
        var hits=ui.Text("",375,620,337,59,21,Gold,frame,face:ui.bold);
        void Update() {
            foreach(var paint in rows)paint();
            hits.Text=$"找到 {count(value)} 种卡牌";
        }
        void Line(string label,int y,Func<string> selected,Action<string> select,params (string key,string text)[] choices) {
            ui.Text(label,39,y,100,50,20,Dim,frame,face:ui.bold);
            foreach(var (item,i) in choices.Prepend((key:"",text:"全部")).Select((pair,i)=>(pair,i))) {
                int col=i%9,row=i/9;
                var b=ui.Hit(151+col*104,y+row*64,96,50,()=>{
                    ui.Sound("select");select(item.key==selected()?"":item.key);Update();
                },frame);
                b.Name="Pick"+label+(item.key==""?"Any":item.key);
                ui.Plate(0,0,96,50,Ink,b,8,2,false,Brass);
                var active=ui.Plate(0,0,96,50,new Color("17605e"),b,8,3,false,Gold,lit:true);
                var text=ui.Text(item.text,0,0,96,50,19,Ivory,b,face:ui.bold,outline:2);
                rows.Add(()=>{active.Visible=selected()==item.key;text.Modulate=active.Visible?Gold:Ivory;});
                b.MouseEntered+=()=>b.Modulate=new Color(1.2f,1.2f,1.2f);
                b.MouseExited+=()=>b.Modulate=Colors.White;
            }
        }
        Line("费用",115,()=>value.Cost<0?"":value.Cost.ToString(),k=>value=value with{Cost=k==""?-1:int.Parse(k)},
            Enumerable.Range(0,8).Select(i=>(i.ToString(),i==7?"7+":i.ToString())).ToArray());
        Line("类型",183,()=>value.Kind,k=>value=value with{Kind=k},("unit","随从"),("spell","法术"),("secret","奥秘"),("weapon","武器"),("location","地标"),("hero","英雄"));
        Line("稀有度",251,()=>value.Rarity,k=>value=value with{Rarity=k},("FREE","基础"),("COMMON","普通"),("RARE","稀有"),("EPIC","史诗"),("LEGENDARY","传说"));
        Line("种族",319,()=>value.Race,k=>value=value with{Race=k},Races);
        Line("派系",451,()=>value.School,k=>value=value with{School=k},Schools);
        Line("状态",519,()=>value.Live switch{true=>"yes",false=>"no",_=>""},
            k=>value=value with{Live=k switch{"yes"=>true,"no"=>false,_=>null}},("yes","实战牌"),("no","仅构筑"));
        ui.Btn("重置",72,613,246,66,()=>{value=new(Group:initial.Group,Text:initial.Text);Update();},false,21,frame,"rotate-ccw");
        ui.Btn("查看卡牌",777,613,285,66,()=>{ui.CloseModal();apply(value);},true,22,frame,"check");
        Update();
    }
}
