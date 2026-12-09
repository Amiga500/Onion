#!/usr/bin/env python3
"""Queue action target must survive playback advancing while Options is open."""
import os
import tempfile
import time
import wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from test_collections_ui import Keys, paths, run, A, B, SELECT
from test_route_b import fixture, UP, R1


def queue_case(root, action, advance, duplicate=False):
    data, songs, q = fixture(root, 2)
    if duplicate:
        songs[2] = songs[0]
    q.write_text('#EXTM3U\n' + '\n'.join(map(str, songs)) + '\n')
    (data/'settings.ini').write_text('destination=2\nvis_mode=0\ncur_index=0\nresume_playing=1\n')
    if advance == 'eof':
        with wave.open(str(songs[0]), 'wb') as f:
            f.setnchannels(1); f.setsampwidth(2); f.setframerate(8000)
            f.writeframes(b'\0\0'*8000*3)
    k = Keys().down(2).tap(SELECT)
    # Options order: Add, Favorite, Move, Remove, Save, Clear, Help.
    if advance == 'help':
        k.tap(UP).tap(A).tap(R1).wait(500).tap(B)
        for _ in range(3 if action == 'remove' else 4):
            k.tap(UP)
    else:
        k.wait(4000).down(3 if action == 'remove' else 2)
    k.tap(A)
    if action == 'move':
        k.tap(UP).tap(A)
    k.wait(500).exit()
    run(root, k)
    expected = [songs[0], songs[1]] if action == 'remove' else [songs[0], songs[2], songs[1]]
    assert paths(q) == list(map(str, expected)), (action, advance, paths(q), expected)
    ini = dict(line.split('=', 1) for line in (data/'settings.ini').read_text().splitlines() if '=' in line)
    assert int(ini['cur_index']) == (1 if action == 'remove' else 2), ini
    assert int(ini['cur_pos_ms']) > 0, ini
    print(f'PASS {action} after {advance}, duplicate={duplicate}: intended row changed, Beta still playing', flush=True)


def stale_files(root, linked=False):
    data, songs, q = fixture(root, 2)
    playlists = data/'playlists'
    if linked:
        external = root/'external'; external.mkdir(); playlists.symlink_to(external, target_is_directory=True)
    else:
        playlists.mkdir()
    old = time.time() - 7200
    owned = [data/(s+'.tmp.A1b2C3') for s in ('settings.ini', 'playlist.m3u', 'favorites.m3u', 'libpadsp_onion.so')]
    saved = playlists/'Mix.m3u.tmp.XyZ789'
    owned.append(saved)
    keep = [data/'notes.tmp.A1b2C3', data/'playlist.m3u.tmp.short', data/'playlist.m3u.tmp.!1b2C3', playlists/'notes.tmp.A1b2C3', playlists/'Mix.m3u']
    recent = data/'playlist.m3u.tmp.recent'
    recent.write_text('recent writer')
    future = data/'favorites.m3u.tmp.Fut123'
    future.write_text('clock moved backward'); os.utime(future, (time.time()+7200,)*2)
    for p in owned + keep:
        p.write_text('test'); os.utime(p, (old, old))
    # Symlink and directory with matching names must never be deleted or followed.
    link = data/'favorites.m3u.tmp.Sym123'; link.symlink_to(keep[0])
    directory = playlists/'Directory.m3u.tmp.Dir123'; directory.mkdir()
    run(root, Keys().exit())
    assert all(not p.exists() for p in owned if not (linked and p == saved)), owned
    if linked: assert saved.is_file()
    assert all(p.exists() for p in keep + [recent, future, directory]) and link.is_symlink()
    assert paths(q) == [str(songs[2])]
    print(f'PASS stale atomic-write cleanup, recent/unrelated/symlink files preserved (linked={linked})', flush=True)


def main():
    with tempfile.TemporaryDirectory(prefix='redamp-queue-options-') as tmp:
        base = Path(tmp)
        cases = [(f'{a}-{b}', lambda p, a=a, b=b: queue_case(p, a, b))
                 for a in ('remove', 'move') for b in ('help', 'eof')]
        cases += [('duplicate', lambda p: queue_case(p, 'remove', 'help', True)),
                  ('duplicate-move', lambda p: queue_case(p, 'move', 'help', True)),
                  ('cleanup', stale_files), ('linked', lambda p: stale_files(p, True))]
        def check(case):
            name, fn = case; root = base/name; root.mkdir(); fn(root)
        with ThreadPoolExecutor(max_workers=4) as pool:
            list(pool.map(check, cases))


if __name__ == '__main__':
    main()
