using Godot;

namespace Ember.Presentation;

internal sealed class SoundPlayer
{
    readonly Dictionary<string,AudioStream> sounds=[];
    readonly AudioStreamPlayer[] channels;
    int channel;
    ulong lastHover;
    bool muted;
    public bool Muted {
        get=>muted;
        set {muted=value;if(value)Stop();}
    }

    public SoundPlayer(Node root,bool autoplay) {
        // Headless audio still exercises cue selection, mixing and disposal.
        channels=autoplay ? [] : new AudioStreamPlayer[8];
        for(int i=0;i<channels.Length;i++) root.AddChild(channels[i]=new AudioStreamPlayer());
        root.TreeExiting+=()=>{Stop();sounds.Clear();};
    }

    void Stop() {
        foreach(var player in channels) {
            player.Stop();
            player.Stream=null;
        }
    }

    public void Play(string id,float volume) {
        if(Muted || channels.Length==0) return;
        if(id.EndsWith("hover")) {
            var now=Time.GetTicksMsec();
            if(now-lastHover<85) return;
            lastHover=now;
        }
        var key=id=="select"?"f1_latch":id.StartsWith("f1_")?id:"ui_"+id;
        if(!sounds.TryGetValue(key,out var s)) sounds[key]=s=GD.Load<AudioStream>($"res://Media/Sfx/sfx_{key}.ogg");
        var audio=channels[channel];channel=(channel+1)%channels.Length;
        audio.Stream=s;audio.VolumeDb=volume;audio.Play();
    }
}
