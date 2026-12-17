using Ember.Presentation;
using Ember.Wire;
using Godot;
using static Ember.Presentation.Palette;

namespace Ember.UI;

internal sealed partial class BattlePage : IBattleHud
{
    int IBattleHud.HandCount=>hand.Count;
    bool IBattleHud.Lift(int instance,out Vector2 center,out float angle) {
        center=default;angle=0;
        if(previous==null || !hand.TryGetValue(instance,out var source))return false;
        center=source.Position+source.Size*.5f;angle=source.RotationDegrees;
        source.Hide();
        int index=0;
        foreach(var slot in previous.Players[previous.Side].Hand) {
            if(slot.Instance==instance || !hand.TryGetValue(slot.Instance,out var card))continue;
            var (at,rotation)=CardMotion.Fan(index++,hand.Count-1);
            var slide=card.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Sine).SetEase(Tween.EaseType.Out);
            slides.Add(slide);
            slide.TweenProperty(card,"position",at,.18);
            slide.TweenProperty(card,"rotation_degrees",rotation,.18);
        }
        return true;
    }

    void IBattleHud.Move(int entity,Vector2 center) {
        if(targets.TryGetValue(entity,out var bar))bar.Position=center-bar.Size*.5f;
    }
    void IBattleHud.Depart(int entity) {
        if(targets.TryGetValue(entity,out var bar))bar.Hide();
    }

    // Called on impact while the previous HUD is still on screen.
    void IBattleHud.Impact(int entity,Event e) {
        if(!targets.TryGetValue(entity,out var bar))return;
        // An impact may change a label before the next authoritative view.
        units.Invalidate(entity);
        if(e.Type is EventType.StatusAdd or EventType.StatusRemove) {
            bool on=e.Type==EventType.StatusAdd;
            if(!on)foreach(var child in bar.GetChildren()) {
                var key=child.Name.ToString();
                if(child is Control badge && key.StartsWith("Flag",StringComparison.Ordinal) &&
                   int.TryParse(key.AsSpan(4),out int mask) && (mask&e.Value)!=0)badge.Hide();
            }
            if(bar.GetNodeOrNull<Control>("Ward")?.Material is ShaderMaterial rim) {
                if((e.Value&(int)UnitFlag.Shield)!=0)rim.SetShaderParameter("warded",on);
                if((e.Value&(int)UnitFlag.Frozen)!=0)rim.SetShaderParameter("chilled",on);
            }
            return;
        }
        var keyName=e.Type switch {EventType.Armor=>"Armor",EventType.PowerDelta=>"Power",EventType.Damage or EventType.Heal or EventType.LifeDelta=>"Hp",_=>null};
        if(keyName==null)return;
        var gem=bar.GetNodeOrNull<Control>(keyName+"Gem");
        var label=(gem??bar).GetNodeOrNull<Label>(keyName);
        if(label==null || !int.TryParse(label.Text,out int old))return;
        int n=Math.Max(0,old+(e.Type==EventType.Damage?-e.Value:e.Value));
        label.Text=n.ToString();
        if(gem!=null)gem.Visible=n!=0;
        if(keyName=="Hp" && bar.GetNodeOrNull<Control>("Life") is {} life) {
            life.Size=new(109*Math.Clamp(n/30f,0,1),4);
            if(n<=10 && life is ColorRect strip)strip.Color=Coral;
        }
    }

    readonly Button?[] powerButtons=new Button?[2];

    static void Bind(Button hit,Action<Contact> animate) {
        hit.MouseEntered+=()=>animate(Contact.Hover);
        hit.MouseExited+=()=>animate(Contact.Rest);
        hit.ButtonDown+=()=>animate(Contact.Pressed);
        hit.ButtonUp+=()=>animate(Contact.Rest);
    }
    void BindClock(Button hit,Label caption) {
        var clock=animation.Stage.Clock;
        Bind(hit,contact=>{
            int offset=contact switch { Contact.Hover=>-1,Contact.Pressed=>3,_=>0 };
            clock.Touch(contact)?.TweenProperty(caption,"position:y",offset,.085);
        });
    }
    void BindPower(int side,Button hit) {
        powerButtons[side]=hit;
        Bind(hit,animation.Stage.Seal(side).Touch);
    }
    void BindWinding() {
        var key=animation.Stage.Winding;
        var button=ui.Hit(100,772,90,90);
        button.Name="Wind";button.TooltipText="上弦";
        bool armed=false;
        button.MouseEntered+=()=>{if(!pages.Selecting)key.Touch(Contact.Hover);};
        button.MouseExited+=()=>{armed=false;key.Touch(Contact.Rest);};
        button.ButtonDown+=()=>{
            armed=!pages.Selecting && !dialogs.ModalOpen;
            if(armed)key.Touch(Contact.Pressed);
        };
        button.ButtonUp+=()=>key.Touch(Contact.Rest);
        button.Pressed+=()=>{
            if(armed && !pages.Selecting && !dialogs.ModalOpen)key.Wind(surface);
            armed=false;
        };
        button.TreeExiting+=()=>{armed=false;key.Release();};
    }
}
