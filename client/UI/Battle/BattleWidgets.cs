using Ember.Model;
using Ember.Precheck;
using Ember.Wire;
using Godot;
using static Godot.GodotObject;
using View=Ember.Wire.View;

namespace Ember.UI;

internal sealed partial class BattlePage
{
    // Keep the interactive subtree only while both the entity and its visible
    // attributes are unchanged. Old screens dispose everything left behind.
    sealed class Widgets<T> where T:notnull
    {
        record Entry(T Appearance,Button Button);
        Dictionary<int,Entry> current=[],prior=[];

        public void Begin(bool consecutive) {
            (prior,current)=(current,prior);
            current.Clear();
            if(!consecutive)prior.Clear();
        }
        public void Clear(){prior.Clear();current.Clear();}
        public void Invalidate(int id)=>current.Remove(id);
        public bool Reuse(UiCanvas ui,int id,T appearance,Vector2 position,out Button button) {
            if(prior.Remove(id,out var old) && old.Appearance.Equals(appearance) &&
               IsInstanceValid(old.Button) && !old.Button.IsQueuedForDeletion()) {
                button=old.Button;
                button.Reparent(ui.Stage,false);
                button.Position=position;
                button.MouseFilter=Control.MouseFilterEnum.Stop;
                button.Modulate=Colors.White;
                button.Show();
                current.Add(id,old);
                return true;
            }
            button=null!;
            return false;
        }
        public void Remember(int id,T appearance,Button button)=>current.Add(id,new(appearance,button));
    }

    readonly record struct UnitLook(Unit Unit,bool Active);
    readonly record struct HandLook(HandSlot Slot,bool Playable,bool Trade,bool Outcast);
    readonly Widgets<UnitLook> units=new();
    readonly Widgets<HandLook> held=new();
    readonly List<Tween> slides=[];

    void StopSlides() {
        foreach(var slide in slides) if(IsInstanceValid(slide) && slide.IsValid())slide.Kill();
        slides.Clear();
    }
    void BeginWidgets(View view) {
        StopSlides();
        bool consecutive=previous!=null && previous.Side==view.Side && previous.Version+1==view.Version;
        units.Begin(consecutive);
        held.Begin(consecutive);
        targets.Clear();
        hand.Clear();
    }

    void BoardUnit(View view,Unit unit,Vector2 center) {
        var look=new UnitLook(unit,BattleChecks.Highlight(view,unit.Id));
        var position=center-new Vector2(65,77);
        int id=unit.Id;
        if(!units.Reuse(ui,id,look,position,out var button)) {
            button=ui.Hit(position.X,position.Y,130,154);
            button.Name=$"Unit{id}";
            button.ButtonDown+=()=>{
                if(previous!=null && targets.GetValueOrDefault(id)==button)input.Entity(id,button,previous);
            };
            Token(unit,button,look.Active);
            inspector.Hover(button,cards[unit.Card] with {Attack=unit.Attack,Health=unit.Hp});
            units.Remember(id,look with{Unit=unit.Clone()},button);
        }
        targets.Add(id,button);
    }

    // Resolve the current command set by instance. Removing the preceding card
    // changes the source index and a summon can change legal insertion slots.
    void SelectHand(int instance,Button button,Card card) {
        if(previous==null || hand.GetValueOrDefault(instance)!=button)return;
        var legal=previous.Legal.Where(c=>c.Kind==Kind.Play && c.Instance==instance).ToList();
        if(legal.Count!=0)input.Select(legal,button,card,previous.Players[previous.Side].Board,instance);
    }
    void TradeHand(int instance,Button button) {
        if(previous==null || hand.GetValueOrDefault(instance)!=button)return;
        var trade=previous.Legal.FirstOrDefault(c=>c.Kind==Kind.Trade && c.Instance==instance);
        if(trade!=null)input.Submit(trade);
    }
}
