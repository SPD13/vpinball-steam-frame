#!/usr/bin/env python3
"""Finds where a SPIKE 2 game keeps its scores, its game over flag and its player up, from its program alone (needs numpy).

    find-addresses.py <spike2_memmap_state.json of VPMU> <folder of programs> <set>...

The folder holds the 'game' program of each set, named after the set (python3 -m zipfile -e <set>.zip): the sets to find, and at least two
of the sets VPMU's authors measured, as references. The programs are stripped, but share Stern's system code: the instructions around
each use of a known address in a reference, without their own addresses, are searched in the other program, where the same place uses the
address looked for. Each unique match votes; a right answer gets nearly all the votes, from every reference, with as many uses in the
code (13 for the scores, 9 for the player up). On 2027-01-01 swars_131h, iron_118h, jpark_116h and rush_119h were each found from the
other three, 12 addresses out of 12. Few votes mean that the code differs: The Beatles has 201 for its scores instead of 4,500, as they
are 32 bits wide ('score_length': 4 in spike2-found.json). current_ball is the byte after current_player.
"""
import collections
import json
import os
import struct
import sys

import numpy as np

WINDOWS = [(a, b) for k in (16, 12, 9, 7) for a, b in ((k // 2, k // 2), (0, k), (k, 0))]  # Instructions before and after a use


class Program:
    def __init__(self, path):
        with open(path, 'rb') as f:
            b = f.read()
        phoff, = struct.unpack_from('<I', b, 0x1c)
        size, count = struct.unpack_from('<HH', b, 0x2a)
        loads = [s for s in (struct.unpack_from('<8I', b, phoff + i * size) for i in range(count)) if s[0] == 1]
        code = next(s for s in loads if s[6] & 1)
        data = next(s for s in loads if s[6] & 2)
        self.data = (data[2], data[2] + data[5])
        self.words = w = np.frombuffer(b, '<u4', code[4] // 4, code[1]).astype(np.uint32)
        literal = (w & 0x0f7f0000) == 0x051f0000  # ldr rd, [pc, #offset]
        movw, movt = (w & 0x0ff00000) == 0x03000000, (w & 0x0ff00000) == 0x03400000
        branch = (w & 0x0e000000) == 0x0a000000
        # The instructions without what changes from a program to another
        self.shape = n = w.copy()
        n[literal] &= 0xff7ff000
        n[movw | movt] &= 0xfff0f000
        n[branch] &= 0xff000000
        # The constant each instruction loads
        self.value = np.zeros(len(w), np.uint32)
        at = np.nonzero(literal)[0]
        offset = (w[at] & 0xfff).astype(np.int64)
        pool = at + 2 + np.where((w[at] >> 23) & 1, offset, -offset) // 4
        ok = (pool >= 0) & (pool < len(w))
        self.value[at[ok]] = w[pool[ok]]
        for i in np.nonzero(movw)[0]:
            for j in range(i + 1, min(i + 10, len(w))):
                if movt[j] and (w[j] ^ w[i]) & 0xf000 == 0:
                    half = lambda x: int((x >> 4) & 0xf000 | x & 0xfff)
                    self.value[i] = half(w[j]) << 16 | half(w[i])
                    break


def votes(reference, program, address):
    found = collections.Counter()
    for i in np.nonzero(reference.value == address)[0]:
        for before, after in WINDOWS:
            if i < before or i + after >= len(reference.shape):
                continue
            pattern = reference.shape[i - before:i + after + 1]
            at = np.nonzero(program.shape[:len(program.shape) - len(pattern)] == pattern[0])[0]
            for k in range(1, len(pattern)):
                at = at[program.shape[at + k] == pattern[k]]
                if not len(at):
                    break
            if len(at) == 1:
                value = int(program.value[at[0] + before])
                if program.data[0] <= value < program.data[1]:
                    found[value] += before + after
    return found


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    with open(sys.argv[1]) as f:
        measured = json.load(f)
    folder, sets = sys.argv[2], sys.argv[3:]
    references = {s: Program(os.path.join(folder, s)) for s in measured if s not in sets and os.path.exists(os.path.join(folder, s))}
    if len(references) < 2:
        sys.exit('At least two sets of %s are needed in %s' % (sys.argv[1], folder))
    for name in sets:
        program = Program(os.path.join(folder, name))
        for key in ('scores', 'game_over', 'current_player'):
            each = [votes(r, program, int(measured[s][key], 16)) for s, r in references.items()]
            best = sum(each, collections.Counter()).most_common(2)
            if not best:
                print('%s %s: NOT FOUND' % (name, key))
                continue
            agree = sum(1 for v in each if v and v.most_common(1)[0][0] == best[0][0])
            print('%s %s: 0x%08X, %d votes (next %d), %d of %d references, %d uses' % (name, key, best[0][0], best[0][1], best[1][1] if len(best) > 1 else 0,
                  agree, len(each), int((program.value == best[0][0]).sum())))


if __name__ == '__main__':
    main()
