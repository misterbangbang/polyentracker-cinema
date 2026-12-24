#!/usr/bin/env python3
"""Cinema 0.6 capture patch; requires exact Cinema 0.5 sources and compiled PTF."""
from pathlib import Path
from datetime import datetime
import hashlib,json,shutil,sys
here=Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit("Usage: python -X utf8 apply_capture.py PATH_TO_TRACKERCE")
root=Path(sys.argv[1]).resolve()
def read(p):return p.read_text(encoding="utf-8")
def digest(p):return hashlib.sha256((read(p).rstrip()+"\n").encode("utf-8")).hexdigest()
try:
    expected=json.loads(read(here/"capture_sha256.json"))
    for name,value in expected.items():
        if digest(root/name)!=value:
            raise ValueError(name+" differs from Cinema CE 0.5; no changes made")
    new="core/source/CinemaCapture.h"
    if (root/new).exists():raise ValueError("CinemaCapture.h already exists")
    fw=root/"build"/"PolyendTracker_CE_1.1.1b.ptf"
    if not fw.is_file():raise ValueError("Existing compiled firmware missing; no changes made")
    changed=[name for name in expected if Path(name).name in ("infoViewer.h","CinemaViewer.inc")]
    sources={name:read(here/"src"/Path(name).name) for name in changed}
    sources[new]=read(here/"src"/"CinemaCapture.h")
    backup=root.parent/("TRACKER_CINEMA_CE_0.5_BACKUP_"+datetime.now().strftime("%Y%m%d_%H%M%S_%f"))
    backup.mkdir()
    for name in changed:
        dst=backup/name;dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(root/name,dst)
    shutil.copy2(fw,backup/fw.name)
    try:
        for name,value in sources.items():
            (root/name).write_text(value,encoding="utf-8")
    except Exception:
        for name in changed:shutil.copy2(backup/name,root/name)
        if (root/new).exists():(root/new).unlink()
        raise
    print("Cinema CE 0.6 capture source applied. Backup:",backup)
except (OSError,ValueError) as e:
    raise SystemExit("STOPPED: "+str(e))
