using Ember.Wire;
using static Ember.Presentation.Palette;
using static Ember.UI.UiCanvas;
using Ember.Presentation;
using Godot;
using static Godot.GodotObject;
using V=Godot.Vector2;

namespace Ember.UI;

internal sealed class JournalRail(UiCanvas ui,UiPages pages,UiDialogs dialogs,CardRenderer prints,CardInspector inspector)
{
    const int Slots=6;
    Node3D? spine,sign;
    Node3D runner=null!;
    readonly MeshInstance3D[] mounts=new MeshInstance3D[Slots];
    readonly ShaderMaterial[] enamel=new ShaderMaterial[Slots];
    readonly Tween?[] motion=new Tween?[Slots];
    JournalEntry? latest,anchor;
    Control? preview;
    int offset;

    public void Clear() {
        foreach(var node in new[]{spine,sign})if(IsInstanceValid(node)){node!.Hide();node.QueueFree();}
        spine=sign=null;offset=0;anchor=latest=null;
        Dismiss();
    }
    void Dismiss() {
        if(IsInstanceValid(preview)){preview!.Hide();preview.QueueFree();}
        preview=null;
    }
    void Mount(SubViewport world) {
        if(IsInstanceValid(spine) && spine!.GetParent()==world)return;
        spine=Foundry.Mount(world,"Journal",Foundry.Alloy());
        spine.Position=new(-7.17f,.53f,.36f);
        sign=Foundry.Mount(world,"TableSign",Foundry.Alloy());
        sign.Position=new(-6.80f,3.95f,.48f);
        runner=(Node3D)spine.FindChild("Runner",true,false);
        for(int i=0;i<Slots;i++) {
            mounts[i]=(MeshInstance3D)spine.FindChild($"Memory{i}",true,false);
            mounts[i].MaterialOverride=enamel[i]=Foundry.Alloy();
        }
    }
    static (string label,string icon) Action(EventType kind)=>kind switch {
        EventType.Attack=>("攻击","swords"),EventType.Cast=>("英雄技能","sparkles"),EventType.Activate=>("激活地标","sun"),
        EventType.Counter=>("被反制","ban"),EventType.Secret=>("布置奥秘","lock"),EventType.Reveal=>("揭示奥秘","eye-off"),
        _=>("出牌","layers")
    };
    static Color Tint(bool mine)=>mine?new Color("4af4cc"):new Color("ff784f");
    void Inspect(BattleCards cards,JournalEntry e,int side,float y) {
        if(pages.Selecting || dialogs.ModalOpen || pages.Page!="board")return;
        Dismiss();inspector.HidePreview();
        bool mine=e.Side==side;
        var (label,icon)=Action(e.Kind);
        string target=e.TargetHero>0?Leaders[e.TargetHero]:e.TargetCard>0?cards[e.TargetCard].Name:"";
        float h=e.Card>0?545:142;
        var layer=ui.Group(134,Math.Clamp(y-h*.5f,110,738-h),360,h);
        layer.Name="ActionDetail";layer.ZIndex=46;preview=layer;
        ui.Shadow(8,0,344,68,layer);
        ui.Plate(8,0,344,68,Ink,layer,14,4,false,Tint(mine));
        ui.Icon(icon,24,17,34,layer,Tint(mine));
        var source=e.Hero>0?Leaders[e.Hero]:mine?"我方":"对手";
        string title=$"第 {e.Turn} 回合   ·   {source}   {label}";
        ui.Text(title,64,target==""?13:3,271,39,20,Ivory,layer,face:ui.Fonts.Bold,outline:2);
        if(target!="")ui.Text($"目标   {target}",51,34,284,29,17,Gold,layer,face:ui.Fonts.Bold);
        if(e.Card>0) {
            var card=ui.Put(new CardInspection(),0,57,360,472,layer);
            card.Build(ui,prints,cards[e.Card],false);
        } else if(e.Hero>0)prints.Cameo(e.Hero,141,66,78,layer);
        else prints.Sleeve(0,155,69,50,68,layer);
        ui.Sound("in_game_hover",-20);
    }
    public void Draw(BattleCards cards,SubViewport world,JournalEntry[] entries,int side,bool skip) {
        Dismiss();Mount(world);
        bool changed=entries.Length>0 && !ReferenceEquals(latest,entries[0]);
        latest=entries.FirstOrDefault();
        int limit=Math.Max(0,entries.Length-Slots);
        if(anchor!=null && offset>0) {
            int index=Array.FindIndex(entries,e=>ReferenceEquals(e,anchor));
            offset=index<0?limit:Math.Min(limit,index);
        } else offset=0;
        Control? page=null;
        void Step(int step) {
            int next=Math.Clamp(offset+step,0,limit);
            if(pages.Selecting || dialogs.ModalOpen || next==offset)return;
            offset=next;ui.Sound("nextpage",-19);Paint(true);
        }
        void Scroll(InputEvent input) {
            if(input is not InputEventMouseButton{Pressed:true} e)return;
            if(e.ButtonIndex==MouseButton.WheelDown)Step(1);
            if(e.ButtonIndex==MouseButton.WheelUp)Step(-1);
        }
        void Paint(bool animate) {
            Dismiss();
            if(page!=null){page.Hide();page.QueueFree();}
            page=ui.Group(0,0,1600,900);page.Name="ActionRail";
            anchor=offset==0?null:entries[offset];
            runner.Position=new(.47f,1.96f-3.92f*offset/Math.Max(1,limit),.14f);
            foreach(int step in new[]{-1,1}) {
                var arrow=ui.Hit(61,375+step*253,44,44,()=>Step(step),page);
                arrow.Name=step<0?"Newer":"Older";arrow.TooltipText=step<0?"较新行动":"更早行动";
                var icon=ui.Icon("chevron-right",9,9,26,arrow,Gold);
                icon.PivotOffset=V.One*13;icon.RotationDegrees=90*step;
                Disable(arrow,step<0?offset==0:offset==limit);
            }
            for(int i=0;i<Slots;i++) {
                var mount=mounts[i];var material=enamel[i];
                if(IsInstanceValid(motion[i]))motion[i]!.Kill();
                mount.Visible=offset+i<entries.Length;
                if(!mount.Visible)continue;
                var e=entries[offset+i];float y=202+78*i;
                var tint=Tint(e.Side==side);
                material.SetShaderParameter("enamel",tint);
                material.SetShaderParameter("hover",0f);
                mount.Rotation=Vector3.Zero;
                var box=ui.Hit(49,y-34,68,68,parent:page);
                box.Name=$"Action{i}";box.MouseDefaultCursorShape=Control.CursorShape.Arrow;
                if(e.Card>0)inspector.BindInspection(box,()=>cards[e.Card],Dismiss);
                if(e.Card>0)ui.Plate(8,8,52,52,Ink,box,0,2,true,Brass,$"Art/{e.Card}");
                else if(e.Hero>0)prints.Cameo(e.Hero,8,8,52,box);
                else prints.Sleeve(0,19,12,30,42,box);
                ui.Plate(42,42,28,28,Ink,box,0,2,true,tint);
                ui.Icon(Action(e.Kind).icon,48,48,16,box,tint);
                if(animate) {
                    var rotate=mount.CreateTween().SetParallel().SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
                    motion[i]=rotate;
                    rotate.TweenProperty(mount,"rotation:x",0,.21).From(-1.18f);
                    box.CreateTween().TweenProperty(box,"scale:y",1f,.16).From(.28f);
                }
                box.MouseEntered+=()=>{
                    if(!pages.Selecting && !dialogs.ModalOpen)material.SetShaderParameter("hover",.73f);
                    Inspect(cards,e,side,y);
                };
                box.MouseExited+=()=>{material.SetShaderParameter("hover",0f);Dismiss();};
                box.GuiInput+=Scroll;
            }
        }
        Paint(!skip && changed && offset==0);
    }
}
