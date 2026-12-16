using Ember.Wire;
using Godot;
using View=Ember.Wire.View;

namespace Ember;

// Offline public-view fixture: same player, timeline, models and FX as a real room.
internal sealed class Showcase
{
    readonly View initial=new(){Side=0,Actor=0,Phase="main",Turn=8,Winner=-1,RemainingMs=75000};
    readonly Action<Reply> receive;
    readonly bool benchmark;
    readonly string? folder;
    readonly List<double> intervals=[];
    ulong last;
    int step,cycle,version,photo;
    double elapsed;
    View view=null!;
    static readonly (int Step,double At,string Name)[] Photos=[(1,.86,"table"),(2,.34,"impact"),
        (2,.42,"death"),(2,.93,"spawn"),(3,.24,"frost"),(4,.26,"fire"),(5,.405,"rain")];
    public Showcase(Action<Reply> receive,bool benchmark,string? folder) {
        this.receive=receive;this.benchmark=benchmark;this.folder=folder;
        int[] mine=[10026,10001,10025,10031,10029,10030];
        int[] enemy=[10047,10043,10052,10044,10048,10046];
        for(int side=0;side<2;side++) {
            var p=new Player{Faction=side+1,Connected=true,Hp=26,Mana=8,Crystals=8,HandCount=side==0?9:5,DeckSize=13};
            p.PowerId=9100+p.Faction;
            if(side==0)p.Hand.Add(new[]{10015,10024,10001,10018,10031,10025,10026,10027,10028}
                .Select((card,i)=>new HandSlot{Card=card,Instance=i+1}));
            initial.Players.Add(p);
            int count=benchmark?6:3;
            for(int i=0;i<count;i++){
                int j=i==1?0:i==0?1:i;
                int hp=side==1 && j==0?4:2;
                p.Board.Add(new Unit{Id=3+side*6+j,Card=(side==0?mine:enemy)[j],Attack=2,Hp=hp,MaxHp=hp,
                    Ready=true,Flags=side==1 && j==0?2:0});
            }
        }
        Advance();
    }
    void Advance() {
        void Ev(string kind,int source,int target,int value,int card,int origin,int batch,int cause=1)=>
            view.Events.Add(new Event{Type=kind,Source=source,Target=target,Value=value,CauseCardId=card,
                OriginId=origin,BatchId=batch,CauseId=cause});
        if(step==0)view=initial.Clone();
        else {view=view.Clone();view.Events.Clear();}
        var mine=view.Players[0].Board;var foe=view.Players[1].Board;
        switch(step) {
            case 1:
                Ev("attack",3,9,0,10026,3,1);Ev("block",0,9,0,10026,3,1);
                Ev("status_remove",0,9,2,10026,3,1);Ev("damage",0,3,2,10026,3,1);
                Ev("death",3,0,10026,10026,3,1);Ev("cast",3,0,10026,10026,3,2,2);
                Ev("summon",1,15,9001,10026,3,3,2);
                mine.RemoveAt(1);mine.Add(new Unit{Id=15,Card=9001,Attack=1,Hp=1,MaxHp=1});foe[1].Flags=0;break;
            case 2:
                Ev("cast",2,4,10053,10053,2,1);Ev("status_add",0,4,8,10053,2,2);mine[0].Flags=8;break;
            case 3:
                Ev("cast",1,9,10036,10036,1,1);Ev("damage",0,9,3,10036,1,2);foe[1].Hp=1;break;
            case 4:
                Ev("cast",1,0,10039,10039,1,1);
                foreach(var u in foe)Ev("damage",0,u.Id,4,10039,1,2);
                foreach(var u in foe)Ev("death",u.Id,0,u.Card,10039,1,2);
                foe.Clear();break;
            case 5:
                Ev("cast",2,0,9102,9102,2,1);Ev("heal",0,2,2,9102,2,2);view.Players[1].Hp=28;break;
        }
        view.Version=++version;
        receive(new Reply{View=view,Room="DEMO"});
        step++;elapsed=0;
    }
    public void Tick(Node host,double delta,bool busy) {
        var now=Time.GetTicksUsec();
        if(benchmark && cycle>0 && last!=0)intervals.Add((now-last)*.001);
        last=now;
        elapsed+=delta;
        if(folder!=null && photo<Photos.Length && step==Photos[photo].Step && elapsed>=Photos[photo].At){
            if(DirAccess.MakeDirRecursiveAbsolute(folder)!=Error.Ok ||
               host.GetViewport().GetTexture().GetImage().SavePng($"{folder}/{Photos[photo++].Name}.png")!=Error.Ok) {
                GD.PushError($"Cannot write showcase frame to {folder}");
                host.GetTree().Quit(1);return;
            }
        }
        if(busy || elapsed<(step==1?1.24:step==2?1.32:.98))return;
        if(step==6){
            cycle++;step=0;
            if(benchmark && cycle==4){
                intervals.Sort();
                GD.Print($"showcase frames={intervals.Count} fps={1000/intervals.Average():F2} p95={intervals[(int)(intervals.Count*.95)]:F2}ms");
                host.GetTree().Quit();return;
            }
            if(folder!=null && !benchmark){host.GetTree().Quit(photo==Photos.Length?0:1);return;}
        }
        Advance();
    }
}
