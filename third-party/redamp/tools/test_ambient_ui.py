#!/usr/bin/env python3
"""Exercise the ambient picker and virtual queue persistence."""
from pathlib import Path
import tempfile
from test_collections_ui import Keys, run, paths, A, B, SELECT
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
