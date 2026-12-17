using Ember.Presentation;

namespace Ember.UI;

internal sealed class ViewPreferences(SoundPlayer audio)
{
    public bool ReduceShake {get;set;}
    public bool SimpleEffects {get;set;}
    public bool Muted {get=>audio.Muted; set=>audio.Muted=value;}
}
