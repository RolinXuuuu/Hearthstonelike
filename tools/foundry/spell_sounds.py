"""Render the original spell cues. Requires numpy and ffmpeg (Vorbis)."""
import argparse
import subprocess
from pathlib import Path

import numpy as np

RATE = 48000
DEST = Path(__file__).resolve().parents[2] / 'client/Media/Sfx'
RNG = np.random.default_rng(24092)


def tone(freq):
    return np.sin(np.cumsum(freq) * (np.pi * 2 / RATE))


def haze(t, low, high):
    spectrum = np.fft.rfft(RNG.standard_normal(len(t)))
    f = np.fft.rfftfreq(len(t), 1 / RATE)
    noise = np.fft.irfft(spectrum * np.exp(-((f - low) / high) ** 2), n=len(t))
    return noise / noise.std()


def cue(ice, hit):
    duration = (.85 if ice else .7) if hit else (.35 if ice else .42)
    t = np.arange(round(duration * RATE)) / RATE
    u = t / duration
    if not hit:
        wind = .23*haze(t, 600, 430) + .08*haze(t, 2700, 2100)
        if ice:
            body = .35*tone(870 + u**2*810) + .15*tone(1320 + u*937)
            body += .13*tone(2140 + u*830) + .07*haze(t, 7100, 2600)
        else:
            body = .66*haze(t, 190, 160) + .45*tone(91 + 151*u**3)
            body += .19*haze(t, 1320, 1100)*np.sin(101*t)**2
        return (wind + body)*np.sin(np.pi*u)**.8
    thump = tone(56 + 171*np.exp(-t*34))*np.exp(-t*10)
    if ice:
        sound = .32*thump + .45*haze(t, 1800, 1900)*np.exp(-t*29)
        for i in range(27):
            local = t - RNG.uniform(0, .24)**1.26
            freq = RNG.uniform(1050, 5900)
            sound += (local>0)*np.sin(local*freq*2*np.pi)*np.exp(-abs(local)*(11+25*(i%3)))*.14
    else:
        sound = .76*thump + .8*haze(t, 117, 116)*np.exp(-t*7.6)
        sound += .65*haze(t, 494, 438)*np.exp(-t*12) + .4*haze(t, 3700, 2900)*np.exp(-t*27)
        for t0 in RNG.uniform(.043, .33, 18):
            sound += haze(t, 2900, 3100)*np.exp(-abs(t-t0)*652)*.14
    return sound


def render(encoder):
    for ice in (True, False):
        for hit in (False, True):
            wave = cue(ice, hit)
            wave[:96] *= np.linspace(0, 1, 96)
            wave[-960:] *= np.linspace(1, 0, 960)
            wave = .89*np.tanh(1.55*wave/np.max(abs(wave)))
            name = ('ice' if ice else 'fire') + ('_break' if hit else '_cast')
            path = DEST / f'sfx_f1_{name}.ogg'
            subprocess.run([encoder, '-v', 'error', '-y', '-f', 'f32le', '-ar', str(RATE), '-ac', '1',
                            '-i', '-', '-c:a', 'libvorbis', '-q:a', '7', str(path)],
                           input=wave.astype('<f4').tobytes(), check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--ffmpeg', default='ffmpeg')
    render(parser.parse_args().ffmpeg)
