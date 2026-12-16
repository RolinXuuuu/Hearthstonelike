"""A rising bowed-glass chord, mechanical strike and short reverse breath."""
import argparse
import subprocess

import numpy as np

from spell_sounds import DEST, RATE, haze, tone


def render():
    t = np.arange(round(.86 * RATE)) / RATE
    lift = np.clip(t / .46, 0, 1)
    sound = (.28*haze(t, 900, 630) + .18*tone(300 + 630*lift**2)) * np.sin(np.pi*lift)**2
    for i, pitch in enumerate((659, 988, 1318, 1976)):
        age = t - .075 - i*.071
        env = np.exp(-abs(age)*7.8) * (1 - np.exp(-np.maximum(age, 0)*187))
        sound += tone(pitch*(1-.06*np.exp(-abs(age)*64))) * env * .49
    tick = t - .24
    sound += (.64*tone(72+224*np.exp(-abs(tick)*35))+.32*haze(t, 2900, 1410))*np.exp(-abs(tick)*24)
    sound[:240] *= np.linspace(0, 1, 240)
    sound[-3600:] *= np.linspace(1, 0, 3600)
    return .88*np.tanh(1.7*sound/np.max(abs(sound)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--ffmpeg', default='ffmpeg')
    subprocess.run([parser.parse_args().ffmpeg, '-v', 'error', '-y', '-f', 'f32le', '-ar', str(RATE), '-ac', '1',
                    '-i', '-', '-c:a', 'libvorbis', '-q:a', '7', str(DEST/'sfx_f1_transmute.ogg')],
                   input=render().astype('<f4').tobytes(), check=True)
