using Ember.Model;
using Godot;
using static Godot.GodotObject;

namespace Ember.UI;

internal sealed class UiPages(Control root,Tabletop table)
{
    Control? pageRoot;
    public event Action? Closing;
    public Control Stage {get;private set;}=null!;
    public string Page {get;private set;}="";
    public CardIndex Cards {get;private set;}=Catalogue.BuiltIn.Index;
    public Label? Note {get;set;}
    public bool Selecting {get;set;}

    public void Screen(string name,CardIndex? cards=null) {
        Closing?.Invoke();
        Cards=cards??Catalogue.BuiltIn.Index;
        if(name=="board" && Page==name && pageRoot!=null){Stage.Hide();Stage.QueueFree();}
        else {
            if(pageRoot!=null){pageRoot.Hide();pageRoot.QueueFree();}
            pageRoot=new Control{Size=new(1600,900)};root.AddChild(pageRoot);
            if(name is not ("home" or "board" or "builder"))table.Open(pageRoot,name);
        }
        Page=name;Note=null;Selecting=false;
        Stage=new Control{Size=new(1600,900)};pageRoot.AddChild(Stage);
        if(name!="board")Stage.CreateTween().TweenProperty(Stage,"modulate:a",1,.18).From(.26f);
    }
    public void Notify(string text){if(IsInstanceValid(Note))Note!.Text=text;}
}
