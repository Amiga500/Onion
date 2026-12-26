#!/usr/bin/env python3
"""Make an update package with only the files changed between two releases.

    python3 -I tools/delta/make_delta.py OLD.zip NEW.zip OUTPUT_FOLDER

Writes RedOnion-update-<old>-to-<new>.zip, to be extracted onto the SD card
of a console with exactly the OLD version, as the full package. The name does
not start with "RedOnion-v": the OTA updaters already installed take the
first package named so for the full one.

It holds the new release's installer and a "delta" folder with an onion.pak
of the changed files (see "An update with the changed files only" in
static/dist/miyoo/app/.tmp_update/install.sh). RetroArch's files are in it
only when its version changed: the full package does not update it otherwise.

Needs 7z.
"""

import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile

SYSTEM = ".tmp_update/"
INSTALLER = "miyoo/app/.tmp_update/"
CORE_PAK = INSTALLER + "onion.pak"
DELTA = INSTALLER + "delta/"
# Not the full package's place: a card with this one and without delta/info
# (a copy cut short) had its whole system removed for it.
DELTA_PAK = DELTA + "onion.pak"
PACKAGES = "App/PackageManager/data/"
RA_PAK = "RetroArch/retroarch.pak"
VERSION = SYSTEM + "onionVersion/version.txt"
RA_VERSION = "RetroArch/onion_ra_version.txt"
TRIGGERS = ("miyoo/app/MainUI", "miyoo354/app/MainUI")
# Of the full package only: the two boot scripts (the installed ones are
# used) and the packages themselves.
FULL_ONLY = (SYSTEM + "updater", SYSTEM + "runtime.sh", CORE_PAK, RA_PAK,
             "RetroArch/ra_package_version.txt")
# Kept by the full package when it removes the old system or RetroArch
KEPT = tuple(SYSTEM + d for d in ("config/", "onionVersion/", "etc/")) + tuple(
    "RetroArch/.retroarch/" + d for d in ("cheats/", "overlay/", "filters/", "thumbnails/"))
# Its MD5 tells two builds of the same version and day (the commit is in it)
BUILD = INSTALLER + "bin/installUI"
RA_USER_FILES = ("RetroArch/.retroarch/retroarch.cfg",)
CLUSTER = 32768
MARGIN_KB = 20480
# Written while the console is used: bftpd's record of the FTP logins
WRITTEN = (SYSTEM + "bin/bftpdutmp",)


class DeltaError(Exception):
    pass


def run(args, cwd=None):
    r = subprocess.run(["7z"] + args, cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        raise DeltaError("7z failed: %s\n%s" % (" ".join(args[:4]), (r.stderr or r.stdout)[-800:]))
    return r.stdout


def listing(archive):
    """path -> (CRC, size) of the files in an archive, and its folders"""
    files = {}
    folders = set()
    text = run(["l", "-slt", archive]).split("----------\n", 1)
    for block in (text[1] if len(text) > 1 else "").split("\n\n"):
        d = dict(l.split(" = ", 1) for l in block.split("\n") if " = " in l)
        if "Path" not in d:
            continue
        path = d["Path"].replace(os.sep, "/")
        if path.startswith("/") or ".." in path.split("/"):
            raise DeltaError("unexpected path in %s: %s" % (archive, path))
        if d.get("Folder") == "+" or d.get("Attributes", "").startswith("D"):
            folders.add(path)
        else:
            files[path] = (d.get("CRC", ""), int(d.get("Size") or 0))
    for path in list(files) + list(folders):
        while os.path.dirname(path):
            path = os.path.dirname(path)
            folders.add(path)
    return files, folders - {"."}


def md5(path):
    with open(path, "rb") as f:
        return hashlib.md5(f.read()).hexdigest()


def extract(archive, paths, dest):
    if not paths:
        return
    with tempfile.NamedTemporaryFile("w", suffix=".lst", delete=False) as f:
        f.write("\n".join(paths) + "\n")
    try:
        run(["x", "-y", "-spd", "-o" + dest, archive, "@" + f.name])
    finally:
        os.unlink(f.name)
    missing = [p for p in paths if not os.path.isfile(os.path.join(dest, p))]
    if missing:
        raise DeltaError("not extracted from %s: %s" % (archive, missing[:3]))


class Release:
    def __init__(self, archive, folder):
        self.zip = os.path.abspath(archive)
        self.folder = folder
        self.loose, self.loose_folders = listing(self.zip)
        for need in (CORE_PAK, RA_PAK, TRIGGERS[0], INSTALLER + "install.sh", BUILD):
            if need not in self.loose:
                raise DeltaError("%s is not a full RedOnion package (no %s)" % (archive, need))
        extract(self.zip, [CORE_PAK, RA_PAK, BUILD], folder)
        self.build = md5(os.path.join(folder, BUILD))
        self.core_pak = os.path.join(folder, CORE_PAK)
        self.ra_pak = os.path.join(folder, RA_PAK)
        self.core, self.core_folders = listing(self.core_pak)
        self.ra, self.ra_folders = listing(self.ra_pak)
        extract(self.core_pak, [VERSION], folder)
        extract(self.ra_pak, [RA_VERSION], folder)
        self.version = self.read(VERSION).strip()
        self.version = self.version[1:] if self.version.startswith("v") else self.version
        self.ra_version = self.read(RA_VERSION).strip()
        if not re.fullmatch(r"[0-9][0-9A-Za-z.\-]*", self.version):
            raise DeltaError("unexpected version in %s: %r" % (archive, self.version))

    def read(self, path):
        with open(os.path.join(self.folder, path), encoding="utf-8") as f:
            return f.read()


def changed(old, new):
    paths = {p for p in new if old.get(p) != new[p]}
    # A folder's ".accent" says what colour its pictures are in
    # (accent_color.sh): with some of them new, the console's own is wrong.
    folders = {os.path.dirname(p) for p in paths}
    paths |= {p for p in new if os.path.basename(p) == ".accent" and os.path.dirname(p) in folders}
    return paths


def make(old_zip, new_zip, out_dir):
    work = tempfile.mkdtemp(prefix="delta-", dir=out_dir)
    try:
        old = Release(old_zip, os.path.join(work, "old"))
        new = Release(new_zip, os.path.join(work, "new"))
        if old.version == new.version:
            raise DeltaError("both packages are version %s: a console could not tell them apart" % new.version)
        stage = os.path.join(work, "stage")
        installer = {p for p in new.loose if p.startswith(INSTALLER) and p != CORE_PAK}
        extract(new.zip, sorted(installer) + [t for t in TRIGGERS if t in new.loose], stage)
        with open(os.path.join(stage, INSTALLER, "install.sh"), encoding="utf-8") as f:
            if "--delta-test" not in f.read():
                raise DeltaError("the installer in %s cannot install an update of this kind" % new_zip)

        # The installer's own files go over the system's (bin/7z, bin/prompt,
        # updater...): the system's always come with it, to be put back.
        replaced = {SYSTEM + p[len(INSTALLER):] for p in installer}
        core = changed(old.core, new.core) | (replaced & set(new.core))
        core.discard(SYSTEM + "updater")
        # Always: the full package, copied before this one, leaves its stub
        core.add(SYSTEM + "runtime.sh")
        if old.ra_version != new.ra_version:
            ra = changed(old.ra, new.ra) - set(RA_USER_FILES)
        else:
            ra = set()
        loose = {p for p in changed(old.loose, new.loose)
                 if p not in FULL_ONLY and p not in TRIGGERS and not p.startswith(INSTALLER)}

        # Compared without case, as on the card (FAT)
        still = {p.lower() for p in list(new.core) + list(new.ra)} | {p.lower() for p in replaced}
        removed = [p for p in old.core if p.startswith((SYSTEM, "App/PackageManager/"))]
        if old.ra_version != new.ra_version:
            removed += [p for p in old.ra if p not in RA_USER_FILES]
        removed = sorted(p for p in removed if p.lower() not in still and not p.startswith(KEPT))
        # Then the folders, the inner ones first, with a "/" at the end. The
        # empty ones too (a package's Roms/<system>): no file says they are
        # there, and Package Manager lists a package by its folder.
        still = {p.lower() for p in new.core_folders | new.ra_folders}
        folders = {p for p in old.core_folders if p.startswith((SYSTEM, "App/PackageManager/"))}
        if old.ra_version != new.ra_version:
            folders |= old.ra_folders
        removed += sorted((p + "/" for p in folders if p.lower() not in still and not (p + "/").startswith(KEPT)),
                          key=lambda p: (-p.count("/"), p))

        pak = os.path.join(work, "pak")
        extract(new.core_pak, sorted(core), pak)
        extract(new.ra_pak, sorted(ra), pak)
        for p in new.core_folders - old.core_folders:
            os.makedirs(os.path.join(pak, p), exist_ok=True)
        if old.ra_version != new.ra_version:
            for p in new.ra_folders - old.ra_folders:
                os.makedirs(os.path.join(pak, p), exist_ok=True)
        os.makedirs(os.path.join(stage, DELTA))
        run(["a", "-mtm=off", os.path.join(stage, DELTA_PAK), "."], cwd=pak)
        extract(new.zip, sorted(loose), stage)
        for p in new.loose_folders - old.loose_folders:
            if not (p + "/").startswith(INSTALLER):
                os.makedirs(os.path.join(stage, p), exist_ok=True)
        extract(new.core_pak, [SYSTEM + "updater"], os.path.join(work, "updater"))
        shutil.copyfile(os.path.join(work, "updater", SYSTEM, "updater"),
                        os.path.join(stage, DELTA, "updater.system"))

        # What must be on the card already: not what the installer replaces
        same = {p for p in new.core if p not in core and p not in replaced}
        hashed = sorted(p for p in same if p.startswith((SYSTEM + "bin/", SYSTEM + "script/")) and p not in WRITTEN)
        sized = sorted(p for p in same if p.startswith(SYSTEM + "lib/") and not re.search(r"[\s'\"\\]", p))
        base = os.path.join(work, "base")
        extract(new.core_pak, hashed, base)
        delta = os.path.join(stage, DELTA)
        size_kb = sum((s + CLUSTER - 1) // CLUSTER * CLUSTER // 1024 for s in
                      [new.core[p][1] for p in core] + [new.ra[p][1] for p in ra] +
                      [new.loose[p][1] for p in installer] + [os.path.getsize(os.path.join(stage, DELTA_PAK))])

        def write(name, lines):
            with open(os.path.join(delta, name), "w", encoding="utf-8", newline="\n") as f:
                f.write("".join(l + "\n" for l in lines))

        write("md5.txt", ("%s  %s" % (md5(os.path.join(base, p)), p) for p in hashed))
        write("sizes.txt", ("%d %s" % (new.core[p][1], p) for p in sized))
        write("removed.txt", removed)
        # "App/Kids Mode": the packages the console copies again, if installed
        write("packages.txt", sorted({"/".join(p[len(PACKAGES):].split("/")[:2])
                                      for p in list(core) + removed + [
                                          f + "/" for f in new.core_folders - old.core_folders]
                                      if p.startswith(PACKAGES) and p[len(PACKAGES):].count("/") > 1}))
        # Last: every file of the installer, to know a copy cut short
        folder = os.path.join(stage, INSTALLER)
        write("installer.md5", ("%s  %s" % (md5(os.path.join(folder, p)), p) for p in sorted(
            os.path.relpath(os.path.join(d, f), folder).replace(os.sep, "/")
            for d, _, fs in os.walk(folder) for f in fs)))
        write("info", ["from=" + old.version, "to=" + new.version, "ra=" + old.ra_version,
                       "build=%s %s" % (old.build, new.build),
                       "need_kb=%d" % (size_kb + MARGIN_KB),
                       "installer=" + md5(os.path.join(delta, "installer.md5"))])

        name = "RedOnion-update-%s-to-%s.zip" % (old.version, new.version)
        out = os.path.join(out_dir, name)
        if os.path.exists(out):
            raise DeltaError("%s is already there" % out)
        run(["a", "-tzip", "-mtc=off", os.path.join(work, name), "."], cwd=stage)
        os.rename(os.path.join(work, name), out)
        print("%s: %.1f MB (full package: %.1f MB)" % (out, os.path.getsize(out) / 1e6,
                                                       os.path.getsize(new.zip) / 1e6))
        print("changed: %d system, %d RetroArch, %d other; removed: %d; checked on the card: %d" % (
            len(core), len(ra), len(loose), len(removed), len(hashed) + len(sized)))
        if not ra and changed(old.ra, new.ra):
            print("RetroArch differs but its version is the same (%s): left out, as the full package does"
                  % new.ra_version)
        return out
    finally:
        shutil.rmtree(work)


def main(argv):
    if len(argv) != 4:
        print(__doc__)
        return 2
    os.makedirs(argv[3], exist_ok=True)
    try:
        make(argv[1], argv[2], os.path.abspath(argv[3]))
    except (DeltaError, OSError) as e:
        print("make_delta: %s" % e, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
