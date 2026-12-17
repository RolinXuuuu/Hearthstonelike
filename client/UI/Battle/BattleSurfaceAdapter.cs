using Ember.Controls;
using Ember.Model;
using Godot;

namespace Ember.UI;

internal sealed class BattleSurfaceAdapter(UiCanvas ui,UiPages pages,CardRenderer prints,
    CardInspector inspector,ViewPreferences preferences) : ISelectionSurface
{
    public bool Selecting {get=>pages.Selecting; set=>pages.Selecting=value;}
    public void HidePreview()=>inspector.HidePreview();
    public bool ReduceShake=>preferences.ReduceShake;
    public bool SimpleEffects=>preferences.SimpleEffects;
    public int Quality=>ui.Table.Quality;
    public Control Stage=>ui.Stage;
    public Texture2D? Illustration(int card)=>ui.Assets.Illustrations.Get(card);
    public void Sound(string id,float volume=-12)=>ui.Sound(id,volume);
    public Control Group(float x,float y,float width,float height,Control? parent=null)=>
        ui.Group(x,y,width,height,parent);
    public ColorRect RectAt(float x,float y,float width,float height,Color color,Control? parent=null)=>
        ui.RectAt(x,y,width,height,color,parent);
    public Control Face(Card card,float x,float y,float width,Control parent,int count=0,bool playable=false)=>
        prints.Face(card,x,y,width,parent,count,playable);
    public (Node3D model,TextureRect image) Emboss(Control host,Card? card,int suit,bool inspect)=>
        prints.Emboss(host,card,suit,inspect);
    public TextureRect Sleeve(int faction,float x,float y,float width,float height,Control? parent=null)=>
        prints.Sleeve(faction,x,y,width,height,parent);
    public Label Impact(string text,Vector2 point,int font,Color tint,Control layer)=>
        ui.Text(text,point.X-69,point.Y-45,138,90,font,tint,layer,face:ui.Fonts.Bold,outline:8);
}
