using static Ember.Presentation.Palette;
using Ember.Wire;
using Godot;

namespace Ember.UI;

internal sealed partial class BattlePage
{
    static readonly (int Flag,string Icon,string Name)[] Badges=[
        ((int)UnitFlag.Frozen,"snowflake","冻结"),((int)UnitFlag.Shield,"shield-check","圣盾"),((int)UnitFlag.Guard,"shield","嘲讽"),((int)UnitFlag.Hidden,"eye-off","潜行"),
        ((int)UnitFlag.Muted,"ban","沉默"),((int)UnitFlag.Windfury,"waves","风怒"),((int)UnitFlag.Reborn,"rotate-ccw","复生"),((int)UnitFlag.LifeSteal,"plus","吸血"),
        ((int)UnitFlag.SpellPower,"sparkles","法术伤害"),((int)UnitFlag.Ephemeral,"hourglass","回合末消失"),((int)UnitFlag.Charge,"swords","冲锋"),
        ((int)UnitFlag.Adjacent,"shuffle","相邻强化"),((int)UnitFlag.Enraged,"flame","受伤强化")
    ];
    readonly Shader aura=GD.Load<Shader>("res://Presentation/Shaders/ward.gdshader");

    void Ward(Control anchor,int mask,bool ready) {
        var material=new ShaderMaterial{Shader=aura};
        material.SetShaderParameter("warded",(mask&(int)UnitFlag.Shield)!=0);
        material.SetShaderParameter("chilled",(mask&(int)UnitFlag.Frozen)!=0);
        material.SetShaderParameter("ready",ready);
        var rim=ui.RectAt(-13,-8,anchor.Size.X+26,anchor.Size.Y+14,Colors.White,anchor);
        rim.Material=material;rim.Name="Ward";
    }

    void HeroHud(Player p,Button hero,int y,bool active) {
        var accent=Accent(p.Faction);
        hero.TooltipText=$"{Factions[p.Faction]} · {Leaders[p.Faction]}";
        if(active || p.Frozen)Ward(hero,p.Frozen?(int)UnitFlag.Frozen:0,active);
        ui.Plate(14,120,124,14,Ink,hero,6,3,false,active?Jade:accent,lit:active);
        ui.RectAt(20,125,109*Math.Clamp(p.Hp/30f,0,1),4,p.Hp<=10?Coral:accent,hero).Name="Life";
        prints.Stat("heart",p.Hp,132,118,55,hero,p.Hp<30).Name="Hp";
        void Counter(string key,string name,int value,int x,int top,int size) {
            var group=ui.Group(x-size*.5f,top-size*.5f,size,size,hero);
            group.Name=name+"Gem";group.Visible=value>0;
            prints.Stat(key,value,size*.5f,size*.5f,size,group).Name=name;
        }
        Counter("armor","Armor",p.Armor,142,66,48);
        Counter("attack","Power",p.Attack,17,118,51);
        if(p.Frozen) {
            ui.Plate(3,33,36,36,Naval,hero,0,3,true,Aqua);
            ui.Icon("snowflake",9,39,24,hero,Aqua);
            hero.TooltipText+=" · 冻结";
        }
        if(p.Weapon>0) {
            var weapon=ui.Hit(600,y+39,85,84);
            ui.Plate(0,0,85,84,Ink,weapon,21,6,false,Gold,$"Art/{p.Weapon}");
            prints.Stat("attack",p.WeaponAttack,8,72,37,weapon);
            prints.Stat("durability",p.Durability,77,72,37,weapon);
            inspector.Hover(weapon,cards[p.Weapon] with {Attack=p.WeaponAttack,Health=p.Durability});
        }
        if(p.Faction==11 || p.Corpses>0) {
            ui.Plate(463,y+61,117,45,Ink,cut:11,lip:4,trim:accent);
            ui.Text($"残骸  {p.Corpses}",464,y+62,115,42,18,Aqua,face:ui.Fonts.Bold,outline:2);
        }
        if(p.Faction==6 && p.Played>0)ui.Text("连击就绪",462,y+62,112,40,18,Gold,face:ui.Fonts.Bold,outline:4);
    }

    void StatusIcons(int mask,Control parent) {
        var statuses=Badges.Where(b=>(mask&b.Flag)!=0).ToArray();
        parent.TooltipText=string.Join(" · ",statuses.Select(b=>b.Name));
        int count=Math.Min(statuses.Length,4);
        for(int i=0;i<count;i++) {
            var (flag,icon,_)=statuses[i];
            float x=65+(i-(count-1)*.5f)*30;
            var badge=ui.Group(x-16,-7,32,32,parent);badge.Name=$"Flag{flag}";
            var color=(UnitFlag)flag switch {
                UnitFlag.Frozen or UnitFlag.Reborn=>Aqua,UnitFlag.LifeSteal=>Coral,_=>Gold
            };
            ui.Plate(0,0,32,32,Ink,badge,0,3,true,color);
            if(i==3 && statuses.Length>4)ui.Text($"+{statuses.Length-3}",0,0,32,32,14,Ivory,badge,face:ui.Fonts.Bold);
            else ui.Icon(icon,6,6,20,badge,color);
        }
    }
}
