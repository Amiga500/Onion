#!/usr/bin/env python3
"""Controller regressions for queue import, terminal resume and Play all."""
import tempfile, wave, subprocess, http.server, threading
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from test_collections_ui import Keys, run, paths, A, SELECT, DOWN, RIGHT
from test_route_b import fixture

def settings(p):
    return dict(line.split('=',1) for line in p.read_text().splitlines() if '=' in line)

def imports(root):
    data,songs,q=fixture(root)
    ext=songs[0].parent/'00.m3u'
    ext.write_text('#EXTM3U\nC:\\Music\\Missing.mp3\nfile:///missing.wav\n')
    def enter():return Keys().wait(900).tap(DOWN).tap(RIGHT).tap(A).tap(A).tap(A).wait(400).exit()
    run(root,enter());assert paths(q)==[str(songs[2])],paths(q)
    ext.write_text('\ufeff#EXTM3U\n./Alpha.wav\nmissing.wav\n./Beta.wav\n')
    run(root,enter());assert paths(q)==list(map(str,songs[:2])),paths(q)
    run(root,Keys().exit());assert paths(q)==list(map(str,songs[:2]))
    print('PASS invalid and mixed external imports preserve/replace persisted queue correctly',flush=True)

def resume(root):
    data=root/'data';data.mkdir();song=root/'one.wav'
    with wave.open(str(song),'wb') as w:
        w.setnchannels(1);w.setsampwidth(2);w.setframerate(8000);w.writeframes(b'\0\0'*8000*3)
    (data/'playlist.m3u').write_text('#EXTM3U\n'+str(song)+'\n')
    ini=data/'settings.ini';ini.write_text('destination=1\ncur_index=0\nresume_playing=1\nrepeat=0\n')
    run(root,Keys().wait(4300).exit());assert settings(ini)['cur_pos_ms']=='0',ini.read_text()
    run(root,Keys().tap(28).wait(1000).tap(28).exit());s=settings(ini)
    assert 400<int(s['cur_pos_ms'])<2900,s
    print('PASS natural completion saves zero; intentional pause preserves position',flush=True)

def playall(root,album=False):
    data,songs,q=fixture(root)
    k=Keys().wait(1000)
    if album:k.tap(RIGHT).tap(A).tap(A)
    else:k.tap(DOWN).tap(A)
    k.down(2).tap(SELECT).down(5).tap(A).tap(A).exit()
    run(root,k);assert paths(q)==list(map(str,songs)),paths(q)
    assert settings(data/'settings.ini')['cur_index']=='0',settings(data/'settings.ini')
    print('PASS Play all starts at first row:', 'album' if album else 'songs',flush=True)

def radio_failure(root):
    data=root/'data';data.mkdir();song=root/'next.wav'
    with wave.open(str(song),'wb') as w:
        w.setnchannels(1);w.setsampwidth(2);w.setframerate(8000);w.writeframes(b'\0\0'*8000*20)
    audio=subprocess.check_output(['ffmpeg','-nostdin','-loglevel','error','-f','lavfi','-i',
        'sine=frequency=440:duration=4','-c:a','libmp3lame','-b:a','128k','-f','mp3','-'])
    hits=[]
    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self,*a):pass
        def do_GET(self):
            hits.append(self.path)
            if len(hits)==1:
                self.send_response(200);self.send_header('Content-Type','audio/mpeg')
                self.send_header('Content-Length',str(len(audio)));self.end_headers();self.wfile.write(audio)
            else:self.send_error(404)
    srv=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
    threading.Thread(target=srv.serve_forever,daemon=True).start()
    try:
        (data/'playlist.m3u').write_text(f'#EXTM3U\nhttp://127.0.0.1:{srv.server_port}/radio.mp3\n{song}\n')
        for repeat in (0,2):
            hits.clear();(data/'settings.ini').write_text(f'destination=1\ncur_index=0\nresume_playing=1\nrepeat={repeat}\n')
            log=run(root,Keys().wait(6800).exit())
            assert len(hits)==2,hits
            assert settings(data/'settings.ini')['cur_index']=='0'
            assert '[play] could not open' in log,log
            print('PASS native radio drop/reconnect 404, repeat',repeat,flush=True)
    finally:srv.shutdown();srv.server_close()

if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='redamp-review-ui-') as tmp:
        def case(i):
            root=Path(tmp)/str(i);root.mkdir()
            if i==0:imports(root)
            elif i==1:resume(root)
            else:playall(root,i==3)
        with ThreadPoolExecutor(max_workers=4) as pool:list(pool.map(case,range(4)))
        root=Path(tmp)/'radio';root.mkdir();radio_failure(root)
