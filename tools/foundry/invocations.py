"""Generate short 48 kHz class cues. The inlay reaches its peak at 0.26 seconds."""
import argparse
import subprocess

import numpy as np

from spell_sounds import DEST, RATE, haze


def score(hero):
    t = np.arange(round(.91 * RATE)) / RATE

    def voice(at, hz, tail, slide=0, bell=0, attack=.005):
        u = np.maximum(t - at, 0)
        phase = (hz*u + slide*.05*(1-np.exp(-u*20))) * (np.pi*2)
        return (np.sin(phase)+bell*np.sin(phase*2.62)*np.exp(-u*8)) * (1-np.exp(-u/attack)) * np.exp(-u/tail)

    def breath(at, hz, width, span):
        return haze(t, hz, width) * np.exp(-((t-at)/span)**2)

    def click(at, hz):
        return voice(at, hz, .059, 85, .77, .00075) + .34*breath(at+.004, 3610, 2500, .008)

    def chord(notes, step, tail):
        return sum(voice(.04+i*step, f, tail, 0, .21) for i,f in enumerate(notes))

    if hero == 1:
        x = click(.04, 280)+click(.23, 189)+voice(.23, 78, .18, 154)+.71*voice(.23, 546, .22, 0, .65)
    elif hero == 2:
        x = .63*breath(.13, 460, 370, .093)+.36*breath(.22, 1400, 1370, .075)+voice(.21, 107, .18, 250)
    elif hero == 3:
        x = click(.021, 321)+.61*voice(.085, 1470, .091, -1040)+.5*breath(.17, 2750, 1920, .087)+click(.27, 501)
    elif hero == 4:
        x = chord([196, 294, 392, 494, 587], .056, .21)+voice(.264, 98, .20, 21, .45)
    elif hero == 5:
        x = chord([523, 659, 784, 1046], .072, .26)+.19*breath(.275, 3200, 2300, .13)
    elif hero == 6:
        x = .55*breath(.062, 3800, 2000, .034)+click(.12, 940)+.6*breath(.216, 1250, 840, .071)+voice(.234, 1320, .18, 0, .49)
    elif hero == 7:
        x = sum(voice(i*.094, f, .11, f*.7, .29) for i,f in enumerate([111, 174, 132, 84]))
        x += .48*breath(.263, 2560, 3200, .05)*np.sin(t*135)**4
    elif hero == 8:
        x = .4*breath(.161, 654, 493, .091)+voice(.03, 58, .27, 415, .37)+voice(.21, 69, .23, 177, .41)
    elif hero == 9:
        x = chord([247, 370, 494], .109, .156)+.29*breath(.217, 1620, 1160, .133)+voice(.264, 123, .171, 89)
    elif hero == 10:
        x = sum(.58*breath(.071+i*.14, f, f*.74, .052)+voice(.018+i*.14, 104, .078, 572) for i,f in enumerate([970, 2140]))
    else:
        x = voice(.056, 62, .33, 13, .4)+.53*chord([1414, 1059, 944, 706], .068, .22)+.22*breath(.256, 4320, 2390, .112)
    x[:192] *= np.linspace(0, 1, 192)
    x[-3400:] *= np.linspace(1, 0, 3400)
    return .86*np.tanh(.138*x/np.sqrt(np.mean(x*x)))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--ffmpeg', default='ffmpeg')
    encoder = parser.parse_args().ffmpeg
    for hero in range(1, 12):
        wave = score(hero)
        path = DEST / f'sfx_f1_power_{hero}.ogg'
        subprocess.run([encoder, '-v', 'error', '-y', '-f', 'f32le', '-ar', str(RATE), '-ac', '1',
                        '-i', '-', '-c:a', 'libvorbis', '-q:a', '7', str(path)],
                       input=wave.astype('<f4').tobytes(), check=True)
        data = subprocess.check_output([encoder, '-v', 'error', '-i', str(path), '-f', 'f32le', '-'])
        audio = np.frombuffer(data, '<f4')
        rms = np.sqrt(np.mean(audio**2))
        # Vorbis may return an extra padded half-block. Check the fade as well as the frame count.
        tail = np.max(abs(audio[len(wave)-240:]))
        assert abs(len(audio)-len(wave))<=1024 and tail<.03 and .065<rms<.15 and max(abs(audio))<.99, (hero, len(audio), tail, rms)
        print(hero, len(audio), round(float(rms), 4), round(float(max(abs(audio))), 3))
