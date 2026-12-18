#!/usr/bin/env python3
"""Real local playback plus the persisted scrobble setting and exported tags."""
import os, tempfile, subprocess
from pathlib import Path
from test_collections_ui import Keys, run, A

with tempfile.TemporaryDirectory(prefix='redamp-scrobble-ui-') as tmp:
    root=Path(tmp);data=root/'data';data.mkdir();music=root/'Music';music.mkdir()
    song=music/'Track.mp3'
    subprocess.run(['ffmpeg','-nostdin','-loglevel','error','-f','lavfi','-i','sine=frequency=440:duration=40',
        '-metadata','artist=Example Artist','-metadata','album=Example Album','-metadata','title=Example Song',
        '-metadata','track=3','-c:a','libmp3lame',str(song)],check=True)
    ini=data/'settings.ini';log=data/'.scrobbler.log'
    ini.write_text('destination=3\ncur_index=-1\n')
    (data/'playlist.m3u').write_text('#EXTM3U\n'+str(song)+'\n')
    run(root,Keys().wait(500).tap(A).down(7).tap(A).exit())
    assert 'scrobble_logging=1' in ini.read_text(),ini.read_text()
    assert not log.exists()
    ini.write_text('destination=1\nscrobble_logging=1\ncur_index=0\nresume_playing=1\nrepeat=0\n')
    os.environ['MA_FAST']='1'
    run(root,Keys().wait(2300).exit())
    lines=log.read_text().splitlines();rows=[x.split('\t') for x in lines if not x.startswith('#')]
    assert lines[:3]==['#AUDIOSCROBBLER/1.1','#TZ/UTC','#CLIENT/RedAmp 1.4.6'],lines
    assert len(rows)==1 and rows[0][:4]==['Example Artist','Example Album','Example Song','3'],rows
    assert rows[0][4] in ('40','41') and rows[0][5]=='L',rows
    ini.write_text('destination=1\nscrobble_logging=0\ncur_index=0\nresume_playing=1\nrepeat=0\n')
    run(root,Keys().wait(1700).exit());assert log.read_text().splitlines()==lines
    print('PASS scrobble UI setting, real tagged MP3, log export and disabled logging')
