#!/usr/bin/env python3
"""Cinema 0.5 experimental AVI patch for the tested Cinema 0.4 source tree."""
from pathlib import Path
from datetime import datetime
import hashlib,json,shutil,sys
here=Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit("Usage: python -X utf8 apply_avi.py PATH_TO_TRACKERCE")
root=Path(sys.argv[1]).resolve()
def read(p):return p.read_text(encoding="utf-8")
def digest(s):return hashlib.sha256((s.rstrip()+"\n").encode("utf-8")).hexdigest()
try:
    expected=json.loads(read(here/"avi_sha256.json"))
    for name,value in expected.items():
        if digest(read(root/name))!=value:
            raise ValueError(name+" differs from Cinema CE 0.4; no changes made")
    new="core/source/CinemaAvi.h"
    if (root/new).exists():raise ValueError("CinemaAvi.h already exists")
    fw=root/"build"/"PolyendTracker_CE_1.1.1b.ptf"
    if not fw.is_file():raise ValueError("Existing compiled firmware missing; no changes made")
    sources={name:read(here/"src"/Path(name).name) for name in expected}
    sources[new]=read(here/"src"/"CinemaAvi.h")
    backup=root.parent/("TRACKER_CINEMA_CE_0.4_BACKUP_"+datetime.now().strftime("%Y%m%d_%H%M%S_%f"))
    backup.mkdir()
    for name in expected:
        dst=backup/name;dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(root/name,dst)
    shutil.copy2(fw,backup/fw.name)
    try:
        for name,value in sources.items():
            (root/name).write_text(value,encoding="utf-8")
    except Exception:
        for name in expected:shutil.copy2(backup/name,root/name)
        if (root/new).exists():(root/new).unlink()
        raise
    print("Cinema CE 0.5 AVI source applied. Backup:",backup)
except (OSError,ValueError) as e:
    raise SystemExit("STOPPED: "+str(e))
