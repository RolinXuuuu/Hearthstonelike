using Ember.Network;
using Ember.Presentation;
using Ember.Wire;
using Godot;

namespace Ember;

// Keep desktop automation and screenshot timing out of the game pages.
internal sealed class LaunchOptions
{
    static readonly string[] Args=OS.GetCmdlineUserArgs();
    static string? Arg(string name)=>Args.FirstOrDefault(x=>x.StartsWith(name+"="))?[(name.Length+1)..];
    static bool Online=>OS.HasFeature("ember_online");
    public string Server {get;}=Arg("--server")??(Online?OnlineServer.Game.AbsoluteUri:"ws://127.0.0.1:9071");
    public string PlayerServer {get;}=Arg("--player")??(Online?OnlineServer.Player:"http://127.0.0.1:9073");
    public string? Scene {get;}=Arg("--scene");
    public string? Hero {get;}=Arg("--hero");
    public bool Second {get;}=Args.Contains("--second");
    public bool Benchmark {get;}=Args.Contains("--benchmark");
    public string? Screens {get;}=Arg("--shots");
    public bool Autoplay {get;}=Args.Contains("--autoplay");
    public bool FastForward=>Autoplay && !Args.Contains("--animate");
    readonly string? capture=Arg("--capture");
    bool captured;
    double elapsed,autoWait,settled;

    public void Tick(Main root,double delta,Timeline timeline,bool changed,bool busy,string page,Action<Command> submit) {
        bool field=Scene=="field";
        if(!Autoplay && !field && capture==null) return;
        elapsed+=delta;
        if(changed)autoWait=Autoplay && !FastForward && timeline.Shown?.Phase==ViewPhase.Mulligan?1.35:field?.38:.065;
        autoWait-=delta;
        if((Autoplay || (field && timeline.Shown?.Version<22)) && autoWait<=0 && !busy && !timeline.Waiting && timeline.Shown is {} playing) {
            if(playing.Phase==ViewPhase.Over) {
                settled+=delta;
                if(FastForward || settled>=1.15) {
                    GD.Print($"match complete {playing.Version} steps hero={playing.Players[playing.Side].Faction} opponent={playing.Players[1-playing.Side].Faction} winner={playing.Winner}");
                    root.Shutdown();return;
                }
            }
            else if(playing.Legal.Count>0) submit(playing.Legal[0]);
        }
        if(capture!=null && !captured && elapsed>1.5 && (Scene!="play" || page=="board") &&
           (!field || (timeline.Shown?.Version>=22 && !timeline.Waiting && autoWait<=-.25))) {
            captured=true;
            using var image=root.GetViewport().GetTexture().GetImage();
            var result=image.SavePng(capture);
            if(result!=Error.Ok)GD.PushError($"Capture failed: {result} ({capture})");
            root.Shutdown(result==Error.Ok?0:1);
            return;
        }
        if((Autoplay || capture!=null) && elapsed>(Autoplay && !FastForward?240:50)) root.Shutdown(2);
    }
}
