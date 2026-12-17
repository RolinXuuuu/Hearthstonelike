using Ember.Wire;
using Catalogue=Ember.Model.Catalogue;
using Godot;
using View=Ember.Wire.View;

namespace Ember;

// Offline public-view fixture: same player, timeline, models and FX as a real room.
internal sealed class Showcase
{
    readonly View initial=new(){Side=0,Actor=0,Phase=ViewPhase.Main,Turn=8,Winner=-1,RemainingMs=75000};
    readonly Action<Reply> receive;
    const int Golem=1000778, Frost=1111365, Fire=1069501, Rain=1069502;
    readonly int child;
    const int Enemy=10, Spawn=17;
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
        var catalogue=Catalogue.BuiltIn;
        var faces=catalogue.Cards.ToDictionary(c=>c.Id);
        child=faces[Golem].Links.Single(x=>x.Kind=="summon").Card;
        int[] mine=[Golem,1000090,1069542,1069668,1112924,1000567,1000648];
        int[] enemy=[1000757,1102228,1080647,1000995,1000045,1000281,1069654];
        int[] hand=[Fire,1069500,1000090,1000077,1112924,1000564,Golem,1000648,1069547];
        for(int side=0;side<2;side++) {
            var hero=catalogue.Roster.Heroes[side==0?2:5];
            var p=new Player{Faction=hero.Id,Connected=true,Hp=26,Mana=8,Crystals=8,HandCount=side==0?hand.Length:5,DeckSize=13};
            p.PowerId=hero.Power.Id;
            p.PowerCost=faces[p.PowerId].Cost;
            if(side==0) p.Hand.Add(hand.Select((card,i)=>new HandSlot{Card=card,Instance=i+1,
                Cost=faces[card].Cost,Attack=faces[card].Attack,Health=faces[card].Health}));
            initial.Players.Add(p);
            int count=benchmark?7:3;
            for(int i=0;i<count;i++) {
                int j=i==1?0:i==0?1:i;
                int hp=side==1 && j==0?4:2;
                p.Board.Add(new Unit{Id=3+side*7+j,Card=(side==0?mine:enemy)[j],Attack=2,Hp=hp,MaxHp=hp,
                    Ready=true,Flags=side==1 && j==0?(int)UnitFlag.Shield:0});
            }
        }
        Advance();
    }
    void Advance() {
        void Ev(EventType kind,int source,int target,int value,int card,int origin,int batch,int cause=1)=>
            view.Events.Add(new Event{Type=kind,Source=source,Target=target,Value=value,CauseCardId=card,
                OriginId=origin,BatchId=batch,CauseId=cause});
        if(step==0)view=initial.Clone();
        else {view=view.Clone();view.Events.Clear();}
        var mine=view.Players[0].Board;var foe=view.Players[1].Board;
        switch(step) {
            case 1:
                Ev(EventType.Attack,3,Enemy,0,Golem,3,1);
                Ev(EventType.Block,0,Enemy,0,Golem,3,1);
                Ev(EventType.StatusRemove,0,Enemy,(int)UnitFlag.Shield,Golem,3,1);
                Ev(EventType.Damage,0,3,2,Golem,3,1);
                Ev(EventType.Death,3,0,Golem,Golem,3,1);
                Ev(EventType.Cast,3,0,Golem,Golem,3,2,2);
                Ev(EventType.Summon,1,Spawn,child,Golem,3,3,2);
                var token=Catalogue.BuiltIn.Index.Find(child)!;
                mine.RemoveAt(1);
                mine.Add(new Unit{Id=Spawn,Card=child,Attack=token.Attack,Hp=token.Health,MaxHp=token.Health});
                foe[1].Flags=0;break;
            case 2:
                Ev(EventType.Cast,2,4,Frost,Frost,2,1);
                Ev(EventType.StatusAdd,0,4,(int)UnitFlag.Frozen,Frost,2,2);
                mine[0].Flags=(int)UnitFlag.Frozen;break;
            case 3:
                Ev(EventType.Cast,1,Enemy,Fire,Fire,1,1);
                Ev(EventType.Damage,0,Enemy,3,Fire,1,2);foe[1].Hp=1;break;
            case 4:
                Ev(EventType.Cast,1,0,Rain,Rain,1,1);
                foreach(var u in foe)Ev(EventType.Damage,0,u.Id,4,Rain,1,2);
                foreach(var u in foe)Ev(EventType.Death,u.Id,0,u.Card,Rain,1,2);
                foe.Clear();break;
            case 5:
                int power=view.Players[1].PowerId;
                Ev(EventType.Cast,2,2,power,power,2,1);
                Ev(EventType.Heal,0,2,2,power,2,2);view.Players[1].Hp=28;break;
        }
        view.Version=++version;
        receive(new Reply{View=view,Room="DEMO"});
        step++;elapsed=0;
    }
    public void Tick(Main host,double delta,bool busy) {
        var now=Time.GetTicksUsec();
        if(benchmark && cycle>0 && last!=0)intervals.Add((now-last)*.001);
        last=now;
        elapsed+=delta;
        if(folder!=null && photo<Photos.Length && step==Photos[photo].Step && elapsed>=Photos[photo].At){
            if(DirAccess.MakeDirRecursiveAbsolute(folder)!=Error.Ok ||
               host.GetViewport().GetTexture().GetImage().SavePng($"{folder}/{Photos[photo++].Name}.png")!=Error.Ok) {
                GD.PushError($"Cannot write showcase frame to {folder}");
                host.Shutdown(1);return;
            }
        }
        if(busy || elapsed<(step==1?1.24:step==2?1.32:.98))return;
        if(step==6){
            cycle++;step=0;
            if(benchmark && cycle==4){
                intervals.Sort();
                GD.Print($"showcase frames={intervals.Count} fps={1000/intervals.Average():F2} p95={intervals[(int)(intervals.Count*.95)]:F2}ms");
                host.Shutdown();return;
            }
            if(folder!=null && !benchmark){host.Shutdown(photo==Photos.Length?0:1);return;}
        }
        Advance();
    }
}
