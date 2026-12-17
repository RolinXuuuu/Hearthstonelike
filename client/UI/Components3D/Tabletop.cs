using Ember.Presentation;
using Godot;

namespace Ember.UI;

// Shared prop atlas, independent of the number of cards and pages on screen.
internal sealed class Tabletop
{
    readonly Studio studio;
    readonly Dictionary<string,AtlasTexture> atlas=[];
    readonly SubViewport props,preview,inspect;
    Node3D? frame;
    Figurine? portrait;
    public SubViewport World {get;private set;}=null!;
    public Node3D Backdrop {get;private set;}=null!;
    public int Quality {get;private set;}=1;
    public Tabletop(Studio studio,Node root) {
        this.studio=studio;
        props=Studio.Viewport(root,1600,900,9);
        void Add(string id,int x,int y,int w,int h,float scale) {
            var prop=studio.Model(props,"Props/"+id,out _);
            prop.Position=Studio.Point(new(x+w*.5f,y+h*.5f));
            prop.Scale=Vector3.One*scale;
            atlas.Add(id,new AtlasTexture{Atlas=props.GetTexture(),Region=new(x,y,w,h),FilterClip=true});
        }
        for(int i=0;i<5;i++)Add(i<3?$"Card{i}":$"CardBack{i-2}",i*320,0,316,446,1.56f);
        Add("Button",0,450,550,154,1.49f);
        Add("Action",0,610,550,154,1.49f);
        Add("Panel",560,452,698,442,4.32f);
        Add("Socket",1262,452,336,215,2.07f);
        int[] relics=[10020,10040,10058];
        for(int i=0;i<relics.Length;i++)Add($"Relic{relics[i]}",i*176,768,131,131,.65f);
        props.RenderTargetUpdateMode=SubViewport.UpdateMode.Once;
        inspect=Studio.Viewport(root,428,604,2.86f);
        inspect.RenderTargetUpdateMode=SubViewport.UpdateMode.Disabled;
        preview=Studio.Viewport(root,512,360,2.31f);
        preview.RenderTargetUpdateMode=SubViewport.UpdateMode.Disabled;
    }
    bool smooth;
    public void QualityLevel(int level) {
        Quality=Math.Clamp(level,0,2);
        if(GodotObject.IsInstanceValid(World))Studio.Quality(World,Quality,smooth);
    }
    public void Attach(SubViewport view,bool smoothEdges) {
        World=view;
        smooth=smoothEdges;
        Studio.Quality(view,Quality,smooth);
    }
    public void Open(Control screen,string page) {
        Attach(Studio.Viewport(screen,1600,900,9,false),false);
        var art=new TextureRect{ExpandMode=TextureRect.ExpandModeEnum.IgnoreSize,
            Texture=World.GetTexture(),Size=new(1600,900),MouseFilter=Control.MouseFilterEnum.Ignore};
        screen.AddChild(art);
        var room=page switch {"board"=>"Arena","builder"=>"Workbench","shop"=>"Shop","collection"=>"Folio",
            "waiting"=>"Lobby","history"=>"Ledger",_=>"Workshop"};
        Backdrop=studio.Model(World,"Environment/"+room,out var surface);
        surface.SetShaderParameter("timber",1f);
        if(page!="board")Backdrop.CreateTween().TweenProperty(Backdrop,"rotation:y",0,.32).From(-.17f)
            .SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
    }
    public Texture2D Prop(string id)=>atlas[id];
    public Texture2D Inspect(string id) {
        ClosePreview();
        frame=studio.Model(inspect,"Props/"+id,out _);
        inspect.RenderTargetUpdateMode=SubViewport.UpdateMode.Always;
        var turn=frame.CreateTween().SetTrans(Tween.TransitionType.Cubic).SetEase(Tween.EaseType.Out);
        turn.TweenProperty(frame,"rotation_degrees:y",0f,.26).From(-17f);
        turn.TweenCallback(Callable.From(()=>inspect.RenderTargetUpdateMode=SubViewport.UpdateMode.Once));
        return inspect.GetTexture();
    }
    public Texture2D Preview(int card) {
        portrait=new Figurine(studio,preview,card);
        portrait.Root.Position=new(0,-1f,0);
        portrait.Root.RotationDegrees=new(-5,-14,0);
        portrait.Root.CreateTween().TweenProperty(portrait.Root,"rotation_degrees:y",9f,.51)
            .SetTrans(Tween.TransitionType.Quad).SetEase(Tween.EaseType.Out);
        preview.RenderTargetUpdateMode=SubViewport.UpdateMode.Always;
        return preview.GetTexture();
    }
    public void ClosePreview() {
        if(frame!=null) {
            frame.Hide();frame.QueueFree();frame=null;
            inspect.RenderTargetUpdateMode=SubViewport.UpdateMode.Disabled;
        }
        if(portrait==null)return;
        portrait.Root.Hide();portrait.Root.QueueFree();portrait=null;
        preview.RenderTargetUpdateMode=SubViewport.UpdateMode.Disabled;
    }
}
