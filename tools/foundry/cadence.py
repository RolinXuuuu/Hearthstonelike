"""Render three short original musical stings for the result mechanism."""
import argparse
import subprocess

import numpy as np

from spell_sounds import DEST, RATE, haze, tone


def strike(t, pitch):
    local = np.maximum(t, 0)
    f = 440 * 2 ** ((pitch - 69) / 12)
    attack = 1 - np.exp(-local * 135)
    body = np.zeros_like(t)
    for ratio, amplitude in ((1, .78), (2.005, .25), (3.01, .12), (4.21, .05)):
        phase = 2 * np.pi * f * ratio * local
        body += np.sin(phase) * amplitude * np.exp(-local * (2.2 + ratio * .68))
    return body * attack


def cadence(notes):
    t = np.arange(round(2.28 * RATE)) / RATE
    sound = .12 * haze(t, 560, 440) * np.exp(-((t - .16) * 13) ** 2)
    for start, pitch in zip((.06, .22, .34, .48, .48, .52), notes, strict=True):
        sound += strike(t-start, pitch)
        sound += .13 * strike(t-start-.13, pitch)
    lock = t - .48
    sound += .88 * tone(51 + 132*np.exp(-np.abs(lock)*31)) * np.exp(-np.abs(lock)*12)
    sound += .28 * haze(t, 2500, 1800) * np.exp(-np.abs(lock)*73)
    sound[:192] *= np.linspace(0, 1, 192)
    sound[-7200:] *= np.linspace(1, 0, 7200)
    return .91*np.tanh(1.63*sound/np.max(abs(sound)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--ffmpeg', default='ffmpeg')
    encoder = parser.parse_args().ffmpeg
    for name, notes in [('victory', (50, 57, 66, 69, 50, 74)), ('defeat', (55, 51, 50, 43, 31, 46)),
                        ('draw', (55, 62, 60, 55, 43, 62))]:
        subprocess.run([encoder, '-v', 'error', '-y', '-f', 'f32le', '-ar', str(RATE), '-ac', '1',
                        '-i', '-', '-c:a', 'libvorbis', '-q:a', '7', str(DEST/f'sfx_f1_{name}.ogg')],
                       input=cadence(notes).astype('<f4').tobytes(), check=True)
