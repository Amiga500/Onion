#!/usr/bin/env python3
"""Timed production UI: natural transitions, cache handoff, delay and manual skip."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time
import wave

ROOT=Path(__file__).resolve().parent.parent
APP=Path(os.environ.get('REDAMP_APP_DIR',ROOT.parent/'App'/'RedAmp'))
EXE=ROOT/'build'/'redamp-host'


def run(root, delay, skip=False, choose=False, pause_prefetch=False):
    root.mkdir();data=root/'data';data.mkdir();songs=[]
    for i, seconds in enumerate((3,20)):
        f=root/f'{i}.wav';songs.append(f)
        with wave.open(str(f),'wb') as w:
            w.setnchannels(1);w.setsampwidth(2);w.setframerate(8000)
            w.writeframes(b'\0\0'*8000*seconds)
    (data/'playlist.m3u').write_text('#EXTM3U\n'+'\n'.join(map(str,songs))+'\n')
    ini=data/'settings.ini';pause=f'track_pause={delay}' if isinstance(delay,int) else f'track_pause_ms={round(delay*1000)}'
    ini.write_text(f'destination={3 if choose else 1}\nvis_mode=0\ncur_index=0\nresume_playing=1\nram_cache=1\n{pause}\n')
    keys=root/'keys';events=[]
    if choose:
        # Audio & Equalizer -> Pause between tracks -> 0.5 seconds.
        events.extend([(500,57,1),(570,57,0)])
        for i in range(6):events.extend([(750+i*200,108,1),(820+i*200,108,0)])
        events.extend([(2000,57,1),(2070,57,0),(2250,57,1),(2320,57,0)])
    if skip:events.extend([(4500,20,1),(4570,20,0)])
    # The host fake DSP resets its pacing clock after a >2-second idle.
    # Use a three-second pause so its catch-up behavior cannot mask the pause.
    if pause_prefetch:events.extend([(1200,28,1),(1270,28,0),(4200,28,1),(4270,28,0)])
    end=8500 if pause_prefetch else 6200 if skip else 7400 if delay else 4800
    events.extend([(end,1,1),(end+70,1,0)])
    keys.write_text(''.join(f'{t} {k} {v}\n' for t,k,v in events))
    env=dict(os.environ, MA_HOME=str(APP), MA_ROOT=str(root), MA_DATA=str(data),
             MA_NO_DSP='1', MA_EVENT_TEST='1', MA_PROFILE='1', M2D_INPUT=str(keys),
             MA_BATTERY_MARKER=str(root/'battery'), MA_STAY_AWAKE_FLAG=str(root/'flag'),
             MA_STAY_AWAKE_OWNER=str(root/'owner'), REDAMP_TEST_OFFLINE='1')
    log=root/'log';start=time.monotonic();advance=None
    with log.open('w') as f:
        p=subprocess.Popen([str(EXE)],env=env,stdout=f,stderr=f)
        try:
            while p.poll() is None and time.monotonic()-start<end/1000+8:
                if advance is None and 'cur_index=1\n' in ini.read_text():advance=time.monotonic()-start
                time.sleep(.025)
            assert p.wait(timeout=2)==0,log.read_text()
        finally:
            if p.poll() is None:p.kill();p.wait()
    text=ini.read_text();assert 'cur_index=1\n' in text,text
    assert int(re.search(r'^cur_pos_ms=(\d+)$',text,re.M)[1])>300,text
    if choose:assert 'track_pause_ms=500\n' in text,text
    elif skip:assert 'track_pause_ms=10000\n' in text,text
    else:
        assert advance is not None,log.read_text()
        elapsed_pause=3 if pause_prefetch else 0
        assert 2.5+delay+elapsed_pause<=advance<=4.7+delay+elapsed_pause,(delay,advance,log.read_text())
    # The next track must be decoded from the ready encoded cache on ordinary transitions.
    if not skip and not choose:
        assert re.search(r'prefetch_hits=[1-9]\d*',log.read_text()),log.read_text()
    if pause_prefetch:
        assert re.search(r'prefetch_loads=1(?:\s|$)',log.read_text()),log.read_text()
    print(f'PASS delay={delay}, manual skip={skip}, setting UI={choose}, prefetch pause={pause_prefetch}, transition={advance}',flush=True)


with tempfile.TemporaryDirectory(prefix='redamp-gap-ui-') as tmp:
    root=Path(tmp)
    run(root/'off',0)
    run(root/'half',0.5)
    run(root/'three',3)
    run(root/'manual',10,skip=True)
    run(root/'setting',0,choose=True)
    run(root/'retain',0,pause_prefetch=True)
