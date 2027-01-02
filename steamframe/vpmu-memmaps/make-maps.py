#!/usr/bin/env python3
"""Makes the memory maps of VPMU's games (this folder's index.json, maps/ and platforms/) from a checkout of VPMU's source.

    make-maps.py <checkout of https://github.com/VPMUnleashed/vpmu>

VPMU's plugin loads the map of the game it runs, from its 'memmaps' folder, as PinMAME's does, and exposes its 'game_state' entries, from
which ScoreTracker records the scores of the games. VPMU ships no map, but has the addresses its authors measured, and scripts that write
maps from them (BSD-3-Clause):
- Stern SPIKE 2: scripts/spike2/spike2_memmap_state.json. Only the sets measured there: each program has addresses of its own. Its
  player_count is left out: on swars_131h it read 4 for 1 player and 8 for 2 (played on 2027-01-01; likely the coins spent), and the tracker
  counts the players who scored without it;
- Stern SPIKE 2, the other sets: spike2-found.json, beside this script, whose addresses find-addresses.py finds in the game's program;
- Cactus Canyon and Pulp Fiction (Chicago Gaming): the 'game_state' of the maps of scripts/cgc/cc_memmap.py and pf_memmap.py;
- Medieval Madness, Attack From Mars and Monster Bash (Chicago Gaming): these run the Williams ROM, whose memory VPMU shows at the same
  addresses, so they use the Williams maps of src/assets/pinmame/memmaps, which steamframe/vpmu.cmake copies beside these.
"""
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
WILLIAMS = {'mmr_300': 'maps/williams/wpc/mm_10.map.json', 'afmr_100': 'maps/williams/wpc/afm_11.map.json', 'mbr_103': 'maps/williams/wpc/mb_106.map.json'}
SPIKE2_PLATFORM = {'cpu': 'ARMv7', 'endian': 'little', 'memory_layout': [{'label': 'Program data', 'address': '0x00008000', 'size': '0x37FF8000', 'type': 'ram'}]}
LICENSE = 'Open Data Commons Open Database License (ODbL) v1.0'


def write(path, data):
    path = os.path.join(HERE, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', newline='\n') as f:
        f.write(json.dumps(data, indent=2) + '\n')


def write_map(path, rom, platform, source, game_state):
    write(path, {'_notes': 'Made by steamframe/vpmu-memmaps/make-maps.py from ' + source, '_fileformat': 0.9,
                 '_metadata': {'version': 1, 'license': LICENSE, 'platform': platform, 'roms': [rom]}, 'game_state': game_state})


def spike2_game_state(m):
    def field(label, start, encoding, length, **more):
        return {'label': label, 'start': '0x%08X' % start, 'encoding': encoding, 'length': length, **more}
    a = {k: int(v, 16) for k, v in m.items() if isinstance(v, str)}
    length = m.get('score_length', 8)
    return {'current_player': field('Player', a['current_player'], 'int', 1),
            'current_ball': field('Ball', a['current_ball'], 'int', 1),
            'game_over': field('Game Over', a['game_over'], 'bool', 1, mask=m['game_over_mask']),
            'scores': [field('Player %d' % (i + 1), a['scores'] + length * i, 'int', length) for i in range(4)]}


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    vpmu = sys.argv[1]
    index = dict(WILLIAMS)
    with open(os.path.join(vpmu, 'scripts/spike2/spike2_memmap_state.json')) as f:
        states = {rom: (m, "VPMU's spike2_memmap_state.json") for rom, m in json.load(f).items()}
    with open(os.path.join(HERE, 'spike2-found.json')) as f:
        for rom, m in json.load(f).items():
            states.setdefault(rom, (m, 'spike2-found.json (find-addresses.py)'))
    for rom, (measured, source) in states.items():
        if rom.startswith('_'):
            continue
        index[rom] = 'maps/stern/spike2/%s.map.json' % rom
        write_map(index[rom], rom, 'stern-spike2', source, spike2_game_state(measured))
    write('platforms/stern-spike2.json', SPIKE2_PLATFORM)
    for rom, script, options in (('ccr_115', 'cc_memmap.py', []), ('pulpf_102', 'pf_memmap.py', ['--set', 'pulpf_102']), ('pulpf_104', 'pf_memmap.py', ['--set', 'pulpf_104'])):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run([sys.executable, '-I', os.path.join(vpmu, 'scripts/cgc', script), *options, '-o', tmp + '/map.json', '--platform', tmp + '/platform.json'], check=True)
            with open(tmp + '/map.json') as f:
                full = json.load(f)
            with open(tmp + '/platform.json') as f:
                platform = json.load(f)
        index[rom] = 'maps/chicago-gaming/%s.map.json' % rom
        write_map(index[rom], rom, full['_metadata']['platform'], "VPMU's " + script, full['game_state'])
        write('platforms/%s.json' % full['_metadata']['platform'], platform)
    write('index.json', dict(sorted(index.items())))
    print('%d sets' % len(index))


if __name__ == '__main__':
    main()
