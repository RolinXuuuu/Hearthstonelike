using Ember.Presentation;
using Ember.Wire;
using Godot;

namespace Ember;

// Keep desktop automation and screenshot timing out of the game pages.
internal sealed class LaunchOptions
{
    static readonly string[] Args=OS.GetCmdlineUserArgs();
    static string? Arg(string name)=>Args.FirstOrDefault(x=>x.StartsWith(name+"="))?[(name.Length+1)..];
    public string Server {get;}=Arg("--server")??"ws://127.0.0.1:9071";
    public string PlayerServer {get;}=Arg("--player")??"http://127.0.0.1:9073";
    public string? Scene {get;}=Arg("--scene");
    public string? Hero {get;}=Arg("--hero");
    public bool Second {get;}=Args.Contains("--second");
    public bool Autoplay {get;}=Args.Contains("--autoplay");
    public bool FastForward=>Autoplay && !Args.Contains("--animate");
    readonly string? capture=Arg("--capture");
    bool captured;
    double elapsed,autoWait,settled;

    public void Tick(Node root,double delta,Timeline timeline,bool changed,bool busy,string page,Action<Command> submit) {
        bool field=Scene=="field";
        if(!Autoplay && !field && capture==null) return;
        elapsed+=delta;
        if(changed)autoWait=Autoplay && !FastForward && timeline.Shown?.Phase=="mulligan"?1.35:field?.38:.065;
        autoWait-=delta;
        if((Autoplay || (field && timeline.Shown?.Version<22)) && autoWait<=0 && !busy && !timeline.Waiting && timeline.Shown is {} playing) {
            if(playing.Phase=="over") {
                settled+=delta;
                if(FastForward || settled>=1.15) {
                    GD.Print($"match complete {playing.Version} steps hero={playing.Players[playing.Side].Faction} opponent={playing.Players[1-playing.Side].Faction} winner={playing.Winner}");
                    root.GetTree().Quit();
                }
            }
            else if(playing.Legal.Count>0) submit(playing.Legal[0]);
        }
        if(capture!=null && !captured && elapsed>1.5 && (Scene!="play" || page=="board") &&
           (!field || (timeline.Shown?.Version>=22 && !timeline.Waiting && autoWait<=-.25))) {
            captured=true;root.GetViewport().GetTexture().GetImage().SavePng(capture);root.GetTree().Quit();
        }
        if((Autoplay || capture!=null) && elapsed>(Autoplay && !FastForward?240:50)) root.GetTree().Quit(2);
    }
}
