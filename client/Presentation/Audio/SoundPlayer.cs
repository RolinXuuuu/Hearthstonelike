using Godot;

namespace Ember.Presentation;

internal sealed class SoundPlayer
{
    readonly Dictionary<string,AudioStream> sounds=[];
    readonly AudioStreamPlayer[] channels=new AudioStreamPlayer[8];
    readonly bool autoplay;
    int channel;
    ulong lastHover;
    public bool Muted {get;set;}

    public SoundPlayer(Node root,bool autoplay) {
        this.autoplay=autoplay;
        for(int i=0;i<channels.Length;i++) root.AddChild(channels[i]=new AudioStreamPlayer());
    }

    public void Play(string id,float volume) {
        if(Muted || autoplay) return;
        if(id.EndsWith("hover")) {
            var now=Time.GetTicksMsec();
            if(now-lastHover<85) return;
            lastHover=now;
        }
        var key=id.StartsWith("f1_")?id:"ui_"+id;
        if(!sounds.TryGetValue(key,out var s)) sounds[key]=s=GD.Load<AudioStream>($"res://Media/Sfx/sfx_{key}.ogg");
        var audio=channels[channel];channel=(channel+1)%channels.Length;
        audio.Stream=s;audio.VolumeDb=volume;audio.Play();
    }
}
