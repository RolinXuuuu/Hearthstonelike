using Ember.Model;
using Ember.Wire;
using Godot;

namespace Ember.Presentation;

// The animation layer can create effects but cannot open a page, dispatch
// commands, select a card or replace a room's authoritative view.
internal interface IBattleSurface
{
    Control Stage {get;}
    bool SimpleEffects {get;}
    bool ReduceShake {get;}
    int Quality {get;}
    Texture2D? Illustration(int card);
    void Sound(string id,float volume=-12);
    Control Group(float x,float y,float width,float height,Control? parent=null);
    ColorRect RectAt(float x,float y,float width,float height,Color color,Control? parent=null);
    Control Face(Card card,float x,float y,float width,Control parent,int count=0,bool playable=false);
    (Node3D model,TextureRect image) Emboss(Control host,Card? card,int suit,bool inspect);
    TextureRect Sleeve(int faction,float x,float y,float width,float height,Control? parent=null);
    Label Impact(string text,Vector2 point,int font,Color tint,Control layer);
}

// Only the HUD knows the controls bound to a particular entity or hand instance.
internal interface IBattleHud
{
    int HandCount {get;}
    bool Lift(int instance,out Vector2 center,out float angle);
    void Move(int entity,Vector2 center);
    void Impact(int entity,Event hit);
    void Depart(int entity);
}
