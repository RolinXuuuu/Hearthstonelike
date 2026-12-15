"""An accelerating spring and a decaying series of individual ratchet teeth."""
import argparse
import subprocess

import numpy as np

from spell_sounds import DEST, RATE, haze, tone


def wind():
    t = np.arange(round(1.23 * RATE)) / RATE
    air = haze(t, 1420, 1150)
    sweep = .18 * (tone(970 - 590*t) + tone(1943 - 1180*t) + air*.38)
    wave = sweep * np.sin(t/1.23*np.pi)**1.6
    for i in range(25):
        a = np.maximum(0, t - 1.18 * (1-(1-i/25)**(1/3)))
        tooth = .4*np.sin(a*2*np.pi*(1770+13*i)) + .6*np.sin(a*2*np.pi*3280) + air*.57
        wave += tooth * (1-np.exp(-a*3100)) * np.exp(-a*133) * (1-i/37)
    return .91 * np.tanh(wave)


def latch():
    t = np.arange(round(.265 * RATE)) / RATE
    alloy = haze(t, 2700, 1500)
    sound = np.zeros_like(t)
    for delay, frequency, strength in [(0, 1040, .68), (.043, 696, 1.)]:
        x = np.maximum(0, t-delay)
        edge = (1-np.exp(-2400*x)) * strength
        click = (.29*alloy + .64*np.sin(2*np.pi*frequency*.39*x))*np.exp(-x*86)
        ring = .29 * np.sin(2*np.pi*frequency*x) + .16 * np.sin(2*np.pi*frequency*2.02*x)
        sound += edge * (click + ring * np.exp(-x*23))
    sound[-960:] *= np.linspace(1, 0, 960)
    return .94 * np.tanh(1.55 * sound)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--ffmpeg', default='ffmpeg')
    encoder = parser.parse_args().ffmpeg
    for name, sound in [('wind', wind()), ('latch', latch())]:
        subprocess.run([encoder, '-v', 'error', '-y', '-f', 'f32le', '-ar', str(RATE), '-ac', '1',
                        '-i', '-', '-c:a', 'libvorbis', '-q:a', '7', str(DEST/f'sfx_f1_{name}.ogg')],
                       input=sound.astype('<f4').tobytes(), check=True)
