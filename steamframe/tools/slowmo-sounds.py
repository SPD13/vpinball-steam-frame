#!/usr/bin/env python3
# Makes the sounds of slow motion near the flippers (src/steamframe/SlowMotion.h), our own, so that they can ship with the fork:
#   slowmo-enter.wav  ~0.35 s  a falling whoosh over a soft low thump, as the game slows down
#   slowmo-hold.wav    4 s     a low, muffled drone with a slow heartbeat, looped while slowed (seamless: every period divides 4 s)
#   slowmo-exit.wav   ~0.2 s   the whoosh rising back
# and those of the rewind (src/steamframe/Rewind.h):
#   rewind-loop.wav    2 s     a tape running backward: fast falling chirps over a hiss, looped while rewinding (seamless)
#   rewind-end.wav   ~0.3 s   a thump and a rising whoosh, as the game starts again
# Pure Python (no numpy), 48 kHz 16-bit stereo.
#
# Usage: steamframe/tools/slowmo-sounds.py [output folder]   (default: src/assets/sounds)

import math
import os
import random
import struct
import sys
import wave

RATE = 48000


def write_wav(path, left, right, peak):
    m = max(max(abs(v) for v in left), max(abs(v) for v in right)) or 1.0
    k = peak / m
    with wave.open(path, 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        frames = bytearray()
        for a, b in zip(left, right):
            frames += struct.pack('<hh', int(max(-1.0, min(1.0, a * k)) * 32767), int(max(-1.0, min(1.0, b * k)) * 32767))
        w.writeframes(bytes(frames))
    print(f'{path}: {len(left) / RATE:.2f} s')


def bandpass_sweep(noise, f0, f1, q):
    """Noise through a band-pass (RBJ biquad) whose center moves from f0 to f1 (exponentially)"""
    out = []
    x1 = x2 = y1 = y2 = 0.0
    n = len(noise)
    for i, x in enumerate(noise):
        f = f0 * (f1 / f0) ** (i / max(1, n - 1))
        w0 = 2 * math.pi * f / RATE
        alpha = math.sin(w0) / (2 * q)
        b0, b2 = alpha, -alpha
        a0, a1, a2 = 1 + alpha, -2 * math.cos(w0), 1 - alpha
        y = (b0 * x + b2 * x2 - a1 * y1 - a2 * y2) / a0
        x2, x1, y2, y1 = x1, x, y1, y
        out.append(y)
    return out


def lowpass(signal, f):
    """One-pole low-pass"""
    a = math.exp(-2 * math.pi * f / RATE)
    out, y = [], 0.0
    for x in signal:
        y = (1 - a) * x + a * y
        out.append(y)
    return out


def whoosh(duration, f0, f1, attack, seed):
    n = int(duration * RATE)
    rnd = random.Random(seed)
    chans = []
    for c in range(2):
        noise = [rnd.uniform(-1, 1) for _ in range(n)]
        band = bandpass_sweep(noise, f0, f1, 1.2)
        env = []
        for i in range(n):
            t = i / RATE
            rise = min(1.0, t / attack)
            fall = (1 - i / n) ** 1.6
            env.append(rise * fall)
        chans.append([b * e for b, e in zip(band, env)])
    return chans


def thump(n, start, f_hi, f_lo, decay, amp):
    """A low sine whose pitch drops, fast decay: a heartbeat or the impact under the whoosh"""
    out = [0.0] * n
    phase = 0.0
    for i in range(int(start * RATE), n):
        t = i / RATE - start
        if t > decay * 6:
            break
        f = f_lo + (f_hi - f_lo) * math.exp(-t / 0.04)
        phase += 2 * math.pi * f / RATE
        attack = min(1.0, t / 0.004)
        out[i] = amp * attack * math.exp(-t / decay) * math.sin(phase)
    return out


def make_enter(folder):
    left, right = whoosh(0.36, 3000.0, 200.0, 0.025, 1)
    low = thump(len(left), 0.0, 75.0, 45.0, 0.12, 0.9)
    left = [a * 0.8 + b for a, b in zip(left, low)]
    right = [a * 0.8 + b for a, b in zip(right, low)]
    write_wav(os.path.join(folder, 'slowmo-enter.wav'), left, right, 0.5)


def make_exit(folder):
    left, right = whoosh(0.2, 300.0, 3000.0, 0.03, 2)
    # Reversed shape: quiet start, the end cut short
    n = len(left)
    env = [math.sin(math.pi * i / n) ** 1.5 for i in range(n)]
    write_wav(os.path.join(folder, 'slowmo-exit.wav'), [a * e for a, e in zip(left, env)], [b * e for b, e in zip(right, env)], 0.4)


def make_hold(folder):
    duration = 4.0
    n = int(duration * RATE)
    # Drone: 55 Hz, its fifth and octave, a slow tremolo (0.5 Hz); every frequency makes whole cycles in 4 s
    drone = []
    for i in range(n):
        t = i / RATE
        trem = 0.8 + 0.2 * math.sin(2 * math.pi * 0.5 * t)
        v = math.sin(2 * math.pi * 55 * t) + 0.45 * math.sin(2 * math.pi * 82.5 * t) + 0.2 * math.sin(2 * math.pi * 110 * t)
        drone.append(0.35 * trem * v)
    # Heartbeat at 60 a minute: lub, then a softer dub
    beat = [0.0] * n
    for k in range(4):
        for start, amp in ((k * 1.0 + 0.1, 1.0), (k * 1.0 + 0.38, 0.6)):
            hb = thump(n, start, 90.0, 50.0, 0.07, amp)
            beat = [a + b for a, b in zip(beat, hb)]
    # Air: muffled noise, its end faded into its start so that the loop does not click
    rnd = random.Random(3)
    chans = []
    fade = int(0.25 * RATE)
    for c in range(2):
        noise = lowpass([rnd.uniform(-1, 1) for _ in range(n + fade)], 400.0)
        air = noise[:n]
        for i in range(fade):
            w = i / fade
            air[i] = air[i] * w + noise[n + i] * (1 - w)
        chans.append([0.25 * a for a in air])
    left = [d + b + a for d, b, a in zip(drone, beat, chans[0])]
    right = [d + b + a for d, b, a in zip(drone, beat, chans[1])]
    write_wav(os.path.join(folder, 'slowmo-hold.wav'), left, right, 0.35)


def make_rewind_loop(folder):
    duration = 2.0
    n = int(duration * RATE)
    # Chirps 12 a second (24 in 2 s), each falling from 2600 to 900 Hz, a little detuned between the two ears
    chirp_period = duration / 24
    chans = []
    rnd = random.Random(4)
    fade = int(0.2 * RATE)
    for c, detune in ((0, 1.0), (1, 1.03)):
        out = [0.0] * n
        for k in range(24):
            start = int(k * chirp_period * RATE)
            length = int(chirp_period * 0.8 * RATE)
            phase = 0.0
            for i in range(length):
                t = i / RATE
                u = i / length
                f = detune * 900.0 * (2600.0 / 900.0) ** (1 - u)
                phase += 2 * math.pi * f / RATE
                env = min(1.0, t / 0.004) * (1 - u) ** 1.2
                out[(start + i) % n] += 0.5 * env * math.sin(phase)
        # Hiss of the tape: band noise with a fast flutter, its end faded into its start
        noise = bandpass_sweep([rnd.uniform(-1, 1) for _ in range(n + fade)], 3500.0, 3500.0, 0.7)
        hiss = noise[:n]
        for i in range(fade):
            w = i / fade
            hiss[i] = hiss[i] * w + noise[n + i] * (1 - w)
        for i in range(n):
            flutter = 0.75 + 0.25 * math.sin(2 * math.pi * 12.0 * i / RATE)
            out[i] = out[i] + 0.6 * hiss[i] * flutter
        chans.append(out)
    write_wav(os.path.join(folder, 'rewind-loop.wav'), chans[0], chans[1], 0.3)


def make_rewind_end(folder):
    left, right = whoosh(0.3, 250.0, 2800.0, 0.12, 5)
    n = len(left)
    env = [math.sin(math.pi * i / n) ** 1.2 for i in range(n)]
    low = thump(n, 0.0, 120.0, 60.0, 0.06, 0.9)
    left = [a * e * 0.7 + b for a, e, b in zip(left, env, low)]
    right = [a * e * 0.7 + b for a, e, b in zip(right, env, low)]
    write_wav(os.path.join(folder, 'rewind-end.wav'), left, right, 0.45)


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..', 'src', 'assets', 'sounds')
    os.makedirs(folder, exist_ok=True)
    make_enter(folder)
    make_hold(folder)
    make_exit(folder)
    make_rewind_loop(folder)
    make_rewind_end(folder)


if __name__ == '__main__':
    main()
