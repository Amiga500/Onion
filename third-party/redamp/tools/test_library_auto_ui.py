#!/usr/bin/env python3
"""Startup validation on/off, both roots, and Search on an existing cached library."""
import tempfile,wave
from pathlib import Path
from test_collections_ui import Keys,run,paths,A,B,Y,DOWN
from keyboard_keys import Keyboard

def wav(p):
    p.parent.mkdir(parents=True,exist_ok=True)
    with wave.open(str(p),'wb') as f:
        f.setnchannels(1);f.setsampwidth(2);f.setframerate(8000);f.writeframes(b'\0\0'*8000*12)

def find_song(root,query):
    k=Keys().wait(1000).down(4).tap(A)
    Keyboard(k).type(query);k.tap(Y).tap(A).exit()
    return run(root,k)

def main():
    with tempfile.TemporaryDirectory(prefix='redamp-auto-index-') as tmp:
        root=Path(tmp);data=root/'data';data.mkdir();ini=data/'settings.ini';q=data/'playlist.m3u'
        ini.write_text('destination=0\nvis_mode=0\ncur_index=-1\n')
        a=root/'Media'/'Music'/'Alpha.wav';b=root/'Music'/'nested'/'Beta.wav';wav(a);wav(b)
        log=run(root,Keys().wait(1200).exit());assert '2 tracks, 0 reused, 2 metadata reads' in log,log
        c=root/'Music'/'new'/'Gamma.wav';wav(c)
        log=find_song(root,'gamma');assert '3 tracks, 2 reused, 1 metadata reads' in log,log
        assert paths(q)==[str(c)],paths(q)
        # Turn off auto-update through the actual Settings menu (L2 from Library).
        k=Keys().tap(15).down(6).tap(A).tap(DOWN).tap(A).exit();run(root,k)
        assert 'auto_update_library=0\n' in ini.read_text(),ini.read_text()
        d=root/'Music'/'new'/'Delta.wav';wav(d)
        # Reset destination only; leave persisted setting off.
        ini.write_text(ini.read_text().replace('destination=3','destination=0'))
        # Do not press A on the empty results (would open keyboard). Verify no queue change.
        k=Keys().wait(1000).down(4).tap(A);Keyboard(k).type('delta');k.tap(Y).exit()
        log=run(root,k);assert '[library] validation:' not in log,log
        assert paths(q)==[str(c)]
        # Manual rescan is still available when auto is off.
        k=Keys().tap(15).down(6).tap(A).tap(A).tap(DOWN).tap(A).wait(1200).exit()
        log=run(root,k);assert 'rescan: 4 tracks, 0 reused, 4 metadata reads' in log,log
        ini.write_text(ini.read_text().replace('destination=3','destination=0'))
        log=find_song(root,'delta');assert '[library] validation:' not in log,log
        assert paths(q)==[str(c),str(d)],paths(q)
        print('PASS dual-root startup update, Search after copying, persisted Off, manual rescan')
if __name__=='__main__':main()
