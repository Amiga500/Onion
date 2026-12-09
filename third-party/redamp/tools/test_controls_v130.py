#!/usr/bin/env python3
"""Shoulder navigation, paging, direct playback and the optional full-screen guide."""
import os, struct, subprocess, tempfile, zlib
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from test_collections_ui import APP, EXE, Keys, run, A, B, X, Y, SELECT
from test_route_b import fixture, UP, DOWN, LEFT, RIGHT, L1, R1, L2, R2, START

def chord(k, first, second):
    k.events.extend([(k.t,first,1),(k.t+40,second,1),(k.t+110,second,0),(k.t+150,first,0)])
    k.t+=280
    return k

def settings(data):
    return dict(line.split('=',1) for line in (data/'settings.ini').read_text().splitlines() if '=' in line)

def list_fixture(root,dest):
    data,songs,q=fixture(root,dest)
    files=[]
    for i in range(25):
        p=songs[0].parent/f'Track{i:02}.wav';os.link(songs[0],p);files.append(p)
    q.write_text('#EXTM3U\n'+'\n'.join(map(str,files))+'\n')
    return data,files

def paging(root):
    data,files=list_fixture(root,2)
    # Medium size queue has 11 rows. Page down twice and back once. Y alone does nothing.
    k=Keys().tap(Y);chord(k,Y,DOWN);chord(k,Y,DOWN);chord(k,Y,UP);k.tap(A).wait(500).exit()
    run(root,k);assert settings(data)['cur_index']=='11',settings(data)
    # Reopen Queue at index 11; use playback controls from a list and seek directly.
    k=Keys().tap(R1).wait(500).tap(L1).wait(500).tap(RIGHT).wait(600).tap(RIGHT).wait(600).tap(LEFT).wait(400).exit()
    run(root,k);ini=settings(data);assert ini['cur_index']=='11',ini
    assert int(ini['cur_pos_ms'])>=5000,ini
    print('PASS Y page down/up, Y alone, L1/R1 track switching and bidirectional seek in Queue',flush=True)

def library(root):
    data,files=list_fixture(root,0)
    # Library Songs list: 25 tracks plus the three originals; medium rows 11 or 10 depending on layout.
    k=Keys().wait(1000).tap(DOWN).tap(A);chord(k,Y,DOWN);chord(k,Y,UP)
    k.tap(SELECT).tap(SELECT).tap(X).tap(R1).wait(450).tap(RIGHT).wait(400).tap(L2).tap(R2).exit()
    run(root,k);ini=settings(data);assert ini['destination']=='0' and ini['cur_index']=='0',ini
    assert int(ini['cur_pos_ms'])>=5000,ini
    assert str(root/'Media/Music/Alpha.wav') in (data/'favorites.m3u').read_text()
    print('PASS Library page return, SELECT open/close, L1/R1/seek and L2/R2 wraparound',flush=True)

def library_home(root):
    data,songs,q=fixture(root,0)
    nested=songs[0].parent/'Nested'/'Deeper';nested.mkdir(parents=True)
    # Songs -> Y Home (focus Songs) -> Right -> Folders -> nested -> deeper.
    # Y Home must jump directly to the grid, with Folders focused. Left selects
    # Songs; A opens the list and A plays Alpha. Paging must not trigger Home.
    k=Keys().wait(1200).tap(DOWN).tap(A).tap(Y).tap(RIGHT).tap(A).tap(A).tap(A)
    k.tap(Y).tap(LEFT).tap(A);chord(k,Y,DOWN);chord(k,Y,UP);k.tap(A).wait(500).exit()
    run(root,k)
    assert settings(data)['cur_index']=='1',settings(data)
    assert q.read_text().splitlines()[-1]==str(songs[0]),q.read_text()
    print('PASS Y Home from indexed lists and nested Folders, category focus, paging preserved',flush=True)

def png_bytes(w,h,rgba=False):
    def chunk(t,p):return struct.pack('>I',len(p))+t+p+struct.pack('>I',zlib.crc32(t+p)&0xffffffff)
    rgb=bytes((17,91,173,255) if rgba else (17,91,173));raw=(b'\0'+rgb*w)*h
    return b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6 if rgba else 2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b'')

def help_case(root,kind):
    data,songs,q=fixture(root,3 if kind=='settings' else 0)
    (data/'settings.ini').write_text(f'destination={3 if kind=="settings" else 0}\nvis_mode=0\ncur_index=0\nresume_playing=1\n')
    app=root/'app';app.mkdir();
    for name in ('fonts','skins','stations.m3u'): (app/name).symlink_to(APP.resolve()/name)
    (app/'help').mkdir()
    if kind in ('valid','settings'):(app/'help/controls.png').write_bytes(png_bytes(640,480,kind=='settings'))
    elif kind=='invalid':(app/'help/controls.png').write_bytes(png_bytes(320,240))
    if kind=='settings':
        # Settings root: Up -> Quit, Up -> help.
        k=Keys().tap(UP).tap(UP).tap(A).wait(900).tap(B).tap(R2).exit()
    else:
        k=Keys().tap(SELECT).tap(UP).tap(A).wait(900).tap(SELECT).tap(SELECT).tap(R2).exit()
    dump=root/'frames';dump.mkdir();keys=root/'keys';keys.write_text(''.join(f'{t} {c} {v}\n' for t,c,v in k.events))
    env=dict(os.environ,MA_HOME=str(app),MA_ROOT=str(root),MA_DATA=str(data),MA_EVENT_TEST='1',MA_NO_DSP='1',M2D_INPUT=str(keys),M2D_DUMP=str(dump),M2D_DUMP_EVERY='2',MA_BATTERY_MARKER=str(root/'battery'),MA_STAY_AWAKE_FLAG=str(root/'flag'),MA_STAY_AWAKE_OWNER=str(root/'owner'))
    p=subprocess.run([str(EXE)],env=env,capture_output=True,text=True,timeout=12);assert p.returncode==0,p.stderr
    full=b'P6\n640 480\n255\n'+bytes((17,91,173))*(640*480)
    has_image=any(f.read_bytes()==full for f in dump.glob('*.ppm'))
    assert has_image==(kind in ('valid','settings')),(kind,has_image,p.stderr)
    assert ('[help] missing or invalid' in p.stderr)==(kind in ('missing','invalid')),p.stderr
    ini=settings(data);assert ini['destination']==('0' if kind=='settings' else '1'),ini
    assert int(ini['cur_pos_ms'])>=1000,ini
    print(f'PASS Controls help {kind}: image validation, return navigation, continued playback',flush=True)

def exit_combo(root):
    data,songs,q=fixture(root,0)
    k=Keys();chord(k,SELECT,START);k.wait(600).tap(R2).exit()
    run(root,k);assert settings(data)['destination']=='0'
    print('PASS SELECT+START exit without opening Options or switching view',flush=True)

def main():
    with tempfile.TemporaryDirectory(prefix='redamp-controls-') as tmp:
        base=Path(tmp)
        tasks=[('paging',paging),('library',library),('library_home',library_home),('exit',exit_combo)]+[(s,lambda p,s=s:help_case(p,s)) for s in ('valid','settings','missing','invalid')]
        def check(task):
            name,fn=task;root=base/name;root.mkdir();fn(root)
        with ThreadPoolExecutor(max_workers=4) as pool:list(pool.map(check,tasks))
if __name__=='__main__':main()
