#!/usr/bin/env python3
"""Offline station retry budget, cancellation, and queue isolation."""
from pathlib import Path
import tempfile
from test_collections_ui import Keys, run, paths, A
START=28
with tempfile.TemporaryDirectory(prefix="redamp-radio-retry-") as d:
    root=Path(d);data=root/"data";data.mkdir()
    queue=data/"playlist.m3u"
    url="http://127.0.0.1:1/no-server"
    queue.write_text("#EXTM3U\n"+url+"\nambient:0\n")
    def reset():
        (data/"settings.ini").write_text("destination=2\ncur_index=-1\nvis_mode=0\n")
    reset()
    err=run(root,Keys().tap(A).wait(8000).exit())
    assert err.count("[radio] retry 1/2 scheduled")==1,err
    assert err.count("[radio] retry 2/2 scheduled")==1,err
    assert err.count("[radio] opening "+url)==3,err
    assert paths(queue)==[url,"ambient:0"]
    print("PASS radio retries twice without cycling stations",flush=True)
    reset()
    err=run(root,Keys().tap(A).wait(700).tap(START).wait(3800).exit())
    assert err.count("[radio] retry 1/2 scheduled")==1,err
    assert err.count("[radio] opening "+url)==1,err
    print("PASS pause cancels pending radio retry",flush=True)

# Recover when a refused station comes online during the retry delay.
import http.server
import socket
import subprocess
import threading
import time
with tempfile.TemporaryDirectory(prefix="redamp-radio-recover-") as d:
    root=Path(d);data=root/"data";data.mkdir()
    track=root/"station.mp3"
    subprocess.run(["ffmpeg","-nostdin","-loglevel","error","-f","lavfi","-i",
                    "sine=frequency=440:duration=12","-c:a","libmp3lame",
                    "-b:a","128k",str(track)],check=True)
    payload=track.read_bytes()
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1",0));port=reserve.getsockname()[1]
    url=f"http://127.0.0.1:{port}/radio"
    (data/"playlist.m3u").write_text("#EXTM3U\n"+url+"\nambient:0\n")
    (data/"settings.ini").write_text("destination=2\ncur_index=-1\nvis_mode=0\n")
    served=threading.Event()
    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            self.send_response(200);self.send_header("Content-Type","audio/mpeg")
            self.end_headers();served.set()
            try:
                for i in range(0,len(payload),4096):
                    self.wfile.write(payload[i:i+4096]);self.wfile.flush();time.sleep(.12)
            except (BrokenPipeError,ConnectionResetError):
                pass
        def log_message(self,*args):pass
    server=[]
    def bring_online():
        time.sleep(1.5)
        with http.server.ThreadingHTTPServer(("127.0.0.1",port),Handler) as httpd:
            server.append(httpd);httpd.serve_forever()
    thread=threading.Thread(target=bring_online,daemon=True);thread.start()
    try:
        err=run(root,Keys().tap(A).wait(6200).exit())
        assert "[radio] retry 1/2 scheduled" in err,err
        assert served.is_set(),err
        ini=dict(line.split("=",1) for line in (data/"settings.ini").read_text().splitlines() if "=" in line)
        assert int(ini["cur_pos_ms"])>0,ini
        assert paths(data/"playlist.m3u")==[url,"ambient:0"]
        print("PASS radio recovers when station comes online",flush=True)
    finally:
        if server:server[0].shutdown()
        thread.join(timeout=3)

# A temporary server error is retried; a missing station is not.
for status,opens in ((503,2),(404,1)):
    with tempfile.TemporaryDirectory(prefix="redamp-radio-status-") as d:
        root=Path(d);data=root/"data";data.mkdir()
        track=root/"station.mp3"
        subprocess.run(["ffmpeg","-nostdin","-loglevel","error","-f","lavfi","-i",
                        "sine=frequency=440:duration=12","-c:a","libmp3lame",
                        "-b:a","128k",str(track)],check=True)
        payload=track.read_bytes();requests=[]
        class Flaky(http.server.BaseHTTPRequestHandler):
            def do_GET(self):
                requests.append(self.path)
                if len(requests)==1:
                    self.send_error(status);return
                self.send_response(200);self.send_header("Content-Type","audio/mpeg")
                self.end_headers()
                try:self.wfile.write(payload);self.wfile.flush();time.sleep(8)
                except (BrokenPipeError,ConnectionResetError):pass
            def log_message(self,*args):pass
        with http.server.ThreadingHTTPServer(("127.0.0.1",0),Flaky) as httpd:
            threading.Thread(target=httpd.serve_forever,daemon=True).start()
            url=f"http://127.0.0.1:{httpd.server_port}/radio"
            (data/"playlist.m3u").write_text("#EXTM3U\n"+url+"\nambient:0\n")
            (data/"settings.ini").write_text("destination=2\ncur_index=-1\nvis_mode=0\n")
            err=run(root,Keys().tap(A).wait(5000).exit())
            httpd.shutdown()
        assert len(requests)==opens,(status,requests,err)
        assert ("decoder ready" in err)==(status==503),err
        print("PASS HTTP",status,"retried" if opens==2 else "not retried",flush=True)

# Own stations live in the data folder: listed first, never rewritten.
from test_collections_ui import APP, RIGHT
with tempfile.TemporaryDirectory(prefix="redamp-own-stations-") as d:
    root=Path(d);data=root/"data";data.mkdir();own=data/"my-stations.m3u"
    ini="destination=0\ncur_index=-1\nvis_mode=0\n"
    open_first=Keys().wait(800).down(3).tap(RIGHT).tap(A).tap(A).wait(600).exit()
    bundled=next(x for x in (APP/"stations.m3u").read_text().splitlines() if x.startswith("http"))
    (data/"settings.ini").write_text(ini)
    run(root,open_first)
    assert paths(data/"playlist.m3u")[0]==bundled
    created=own.read_text();assert created.startswith("#EXTM3U\n") and not paths(own),created
    text="#EXTM3U\n#EXTINF:-1,Typo\nwww.example.org\n#EXTINF:-1,Mine\nhttp://127.0.0.1:1/mine\n"
    own.write_text(text);(data/"playlist.m3u").unlink();(data/"settings.ini").write_text(ini)
    err=run(root,open_first)
    assert paths(data/"playlist.m3u")[0]=="http://127.0.0.1:1/mine",err
    assert "[radio] opening http://127.0.0.1:1/mine" in err,err
    assert "skipped 1 invalid line(s)" in err,err
    assert own.read_text()==text
    print("PASS own stations created, listed first and left unchanged",flush=True)
