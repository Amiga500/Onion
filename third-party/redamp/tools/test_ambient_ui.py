#!/usr/bin/env python3
"""Exercise the ambient picker and virtual queue persistence."""
from pathlib import Path
import tempfile
from test_collections_ui import Keys, run, paths, A, B, X, SELECT
UP=103
with tempfile.TemporaryDirectory(prefix="redamp-ambient-ui-") as d:
    root=Path(d);data=root/"data";data.mkdir()
    (data/"settings.ini").write_text("destination=0\nvis_mode=0\ncur_index=-1\n")
    k=Keys().wait(700).down(3).tap(A).tap(A).exit()
    run(root,k)
    assert paths(data/"playlist.m3u")==["ambient:0"]
    # Reload must retain virtual entries.
    run(root,Keys().exit())
    assert paths(data/"playlist.m3u")==["ambient:0"]
    print("Ambient picker and queue persistence: PASS")

# Ocean Tides survives queue serialization and reload.
with tempfile.TemporaryDirectory(prefix="redamp-ambient-water-") as d:
    root=Path(d);data=root/"data";data.mkdir()
    (data/"settings.ini").write_text("destination=0\nvis_mode=0\ncur_index=-1\n")
    k=Keys().wait(700).down(3).tap(A).down(4).tap(A).exit()
    run(root,k)
    assert paths(data/"playlist.m3u")==["ambient:4"]
    run(root,Keys().exit())
    assert paths(data/"playlist.m3u")==["ambient:4"]
    print("Ocean Tides picker and queue persistence: PASS")

# X toggles the selected preset in Favorites without changing the queue.
with tempfile.TemporaryDirectory(prefix="redamp-ambient-favorite-") as d:
    root=Path(d);data=root/"data";data.mkdir()
    settings=data/"settings.ini"
    settings.write_text("destination=0\nvis_mode=0\nlast_view=0\ncur_index=-1\n")
    queue=data/"playlist.m3u"
    queue.write_text("#EXTM3U\nambient:0\n")
    run(root,Keys().wait(700).down(3).tap(A).down(4).tap(X).exit())
    assert paths(data/"favorites.m3u")==["ambient:4"]
    assert paths(queue)==["ambient:0"]
    settings.write_text("destination=0\nvis_mode=0\nlast_view=0\ncur_index=-1\n")
    run(root,Keys().wait(700).down(3).tap(A).down(4).tap(X).exit())
    assert paths(data/"favorites.m3u")==[]
    assert paths(queue)==["ambient:0"]
    print("Ambient X toggles persistent favorite without changing queue: PASS")
