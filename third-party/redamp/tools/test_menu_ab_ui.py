#!/usr/bin/env python3
"""Shared menu A/B preference and category order through real UI events."""
from pathlib import Path
import tempfile
from test_collections_ui import Keys, run, paths, A, B, SELECT, X, DOWN

with tempfile.TemporaryDirectory(prefix="redamp-menu-ab-") as d:
    root=Path(d); data=root/"data"; data.mkdir()
    flag=root/".tmp_update/config/.swapab"; flag.parent.mkdir(parents=True)
    queue=data/"playlist.m3u"; fav=data/"favorites.m3u"
    def reset():
        (data/"settings.ini").write_text("destination=0\nvis_mode=0\ncur_index=-1\n")
    for mode in ("missing","empty","zero","removed"):
        if mode=="empty": flag.touch()
        elif mode=="zero": flag.write_text("0")
        elif mode=="removed": flag.unlink()
        confirm,back=(B,A) if flag.exists() else (A,B)
        reset()
        # Enter Ambient, back to grid, reopen, favorite and play first preset.
        k=Keys().wait(700).down(3).tap(confirm).tap(back).tap(confirm)
        k.tap(X).tap(confirm).exit()
        run(root,k)
        assert paths(queue)==["ambient:0"],(mode,paths(queue))
        assert paths(fav)==(["ambient:0"] if mode in ("missing","zero") else []),mode
        print("PASS menu A/B flag",mode,flush=True)
    reset()
    # Ambient category -> Library Views -> next category -> Internet Radio.
    k=Keys().wait(700).down(3).tap(A).tap(SELECT).tap(A).tap(DOWN).tap(A).tap(X).exit()
    run(root,k)
    assert len(paths(fav))==1 and paths(fav)[0].startswith(("http://","https://")),paths(fav)
    print("PASS Ambient precedes Internet Radio in Library Views",flush=True)

# A running foreground player re-reads the flag on SIGCONT. The menu
# mapping changes while the same Ambient list is active.
import os
import signal
import subprocess
import time
from test_collections_ui import APP, EXE, MENU
with tempfile.TemporaryDirectory(prefix="redamp-menu-ab-resume-") as d:
    root=Path(d); data=root/"data"; data.mkdir()
    (data/"settings.ini").write_text("destination=0\nvis_mode=0\ncur_index=-1\n")
    flag=root/".tmp_update/config/.swapab"; flag.parent.mkdir(parents=True)
    k=Keys().wait(700).down(3).tap(A).wait(2200).tap(B).wait(400).exit()
    keys=root/"keys"
    keys.write_text("".join(f"{t} {c} {v}\n" for t,c,v in k.events))
    env=dict(os.environ, MA_HOME=str(APP), MA_ROOT=str(root), MA_DATA=str(data),
             MA_EVENT_TEST="1", MA_NO_DSP="1", M2D_INPUT=str(keys),
             MA_BATTERY_MARKER=str(root/"battery"), MA_STAY_AWAKE_FLAG=str(root/"flag"),
             MA_STAY_AWAKE_OWNER=str(root/"owner"))
    p=subprocess.Popen([str(EXE)],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    try:
        time.sleep(2.6)
        flag.touch()
        p.send_signal(signal.SIGCONT)
        _,stderr=p.communicate(timeout=10)
        assert p.returncode==0,stderr
        assert b"[standby] resumed" in stderr,stderr
        assert paths(data/"playlist.m3u")==["ambient:0"]
    finally:
        if p.poll() is None: p.kill();p.wait()
    print("PASS A/B updated on resume without relaunching",flush=True)
