#!/usr/bin/env python3
"""Timed production event loop: OS blank ownership, manual and automatic blanking."""
import os
from pathlib import Path
import subprocess
import tempfile
import time
import wave

ROOT=Path(__file__).resolve().parent.parent
APP=Path(os.getenv('REDAMP_APP_DIR',ROOT.parent/'App/RedAmp'))
EXE=ROOT/'build/redamp-host'


def until(pred, desc, timeout=5):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if pred(): return
        time.sleep(.025)
    raise AssertionError(desc)


def fixture(base, auto=0):
    data=base/'data';data.mkdir();cpu=base/'cpu';cpu.mkdir();backlight=base/'pwm'
    (cpu/'scaling_governor').write_text('ondemand\n')
    (cpu/'scaling_max_freq').write_text('1200000\n')
    (cpu/'scaling_min_freq').write_text('200000\n')
    (cpu/'scaling_available_frequencies').write_text('200000 600000 800000 1000000 1200000\n')
    backlight.write_text('50\n')
    song=base/'Song.wav'
    with wave.open(str(song),'wb') as w:
        w.setnchannels(1);w.setsampwidth(2);w.setframerate(8000)
        w.writeframes(b'\0\0'*8000*100)
    (data/'playlist.m3u').write_text('#EXTM3U\n'+str(song)+'\n')
    (data/'settings.ini').write_text(f'destination=1\nvis_mode=0\ncur_index=0\nresume_playing=1\nbattery_cpu=1\nauto_screen_off={auto}\n')
    keys=base/'keys';keys.write_text('')
    env=dict(os.environ, MA_HOME=str(APP),MA_ROOT=str(base),MA_DATA=str(data),
             MA_EVENT_TEST='1', MA_NO_DSP='1', MA_PROFILE='1', M2D_INPUT=str(keys),
             MA_CPU_TEST_ROOT=str(cpu),MA_BACKLIGHT_TEST_PATH=str(backlight),
             MA_BATTERY_MARKER=str(base/'battery'),MA_STAY_AWAKE_FLAG=str(base/'flag'),
             MA_STAY_AWAKE_OWNER=str(base/'owner'),REDAMP_TEST_OFFLINE='1')
    return data,cpu,backlight,keys,env


with tempfile.TemporaryDirectory(prefix='redamp-power-ui-') as tmp:
    base=Path(tmp);data,cpu,pwm,keys,env=fixture(base)
    keys.write_text('8000 1 1\n8040 1 0\n')
    log=base/'log';cap=cpu/'scaling_max_freq'
    with log.open('w') as f:
        p=subprocess.Popen([str(EXE)],env=env,stdout=f,stderr=f)
        try:
            until(lambda:(base/'flag').exists(),'playback')
            assert cap.read_text().strip()=='1200000'
            pwm.write_text('0\n')
            until(lambda:cap.read_text().strip()=='800000','external blank cap')
            assert pwm.read_text().strip()=='0' and not (data/'backlight.saved').exists()
            pwm.write_text('50\n')
            until(lambda:cap.read_text().strip()=='1200000','external wake restoration')
            assert pwm.read_text().strip()=='50'
            assert p.wait(timeout=10)==0,log.read_text()
        finally:
            if p.poll() is None:p.kill();p.wait()
    assert '[screen] external backlight off' in log.read_text()
    assert '[screen] external backlight on' in log.read_text()
    assert int(next(x.split('=')[1] for x in (data/'settings.ini').read_text().splitlines() if x.startswith('cur_pos_ms=')))>5000
    assert cap.read_text().strip()=='1200000'
    assert not (cpu/'owner').exists()
    print('PASS OS-owned backlight blank/wake, cap restoration, uninterrupted playback')

with tempfile.TemporaryDirectory(prefix='redamp-auto-off-') as tmp:
    base=Path(tmp);data,cpu,pwm,keys,env=fixture(base,30)
    keys.write_text('33500 29 1\n33540 29 0\n35000 1 1\n35040 1 0\n')
    log=base/'log';cap=cpu/'scaling_max_freq'
    with log.open('w') as f:
        p=subprocess.Popen([str(EXE)],env=env,stdout=f,stderr=f)
        try:
            until(lambda:(base/'flag').exists(),'playback')
            until(lambda:'[screen] off (host)' in log.read_text(),'30s automatic blank',34)
            until(lambda:cap.read_text().strip()=='800000','automatic blank cap')
            until(lambda:'[screen] on (host)' in log.read_text(),'button wake',6)
            until(lambda:cap.read_text().strip()=='1200000','button wake restoration')
            assert p.wait(timeout=5)==0,log.read_text()
        finally:
            if p.poll() is None:p.kill();p.wait()
    ini=(data/'settings.ini').read_text()
    assert 'auto_screen_off=30\n' in ini and 'battery_cpu=1\n' in ini
    assert int(next(x.split('=')[1] for x in ini.splitlines() if x.startswith('cur_pos_ms=')))>30000
    assert pwm.read_text().strip()=='50' and not (cpu/'owner').exists()
    print('PASS 30s automatic screen off, uninterrupted playback, button wake and CPU restoration')
