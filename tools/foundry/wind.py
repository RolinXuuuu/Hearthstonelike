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


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--ffmpeg', default='ffmpeg')
    subprocess.run([parser.parse_args().ffmpeg, '-v', 'error', '-y', '-f', 'f32le', '-ar', str(RATE), '-ac', '1',
                    '-i', '-', '-c:a', 'libvorbis', '-q:a', '7', str(DEST/'sfx_f1_wind.ogg')],
                   input=wind().astype('<f4').tobytes(), check=True)
