#!/usr/bin/env python3
from pathlib import Path
from datetime import datetime
import hashlib,json,shutil,sys
here=Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit("Usage: python -X utf8 apply_sync.py PATH_TO_TRACKERCE")
root=Path(sys.argv[1]).resolve()
def read(p): return p.read_text(encoding="utf-8")
try:
    expected=json.loads(read(here/"sync_sha256.json"))
    sources={name:read(root/name) for name in expected}
    for name,value in sources.items():
        if hashlib.sha256(value.encode("utf-8")).hexdigest()!=expected[name]:
            raise ValueError(name+" differs from Cinema CE 0.3; no changes made")
    for name in sources:
        sources[name]=read(here/"src"/Path(name).name)
    new="core/interface/infoViewer/CinemaSync.h"
    if (root/new).exists():raise ValueError("CinemaSync.h already exists")
    fw=root/"build"/"PolyendTracker_CE_1.1.1b.ptf"
    if not fw.is_file(): raise ValueError("Existing compiled firmware missing; no changes made")
    backup=root.parent/("TRACKER_CINEMA_CE_0.3_BACKUP_"+datetime.now().strftime("%Y%m%d_%H%M%S"))
    backup.mkdir()
    for name in sources:
        dest=backup/name;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(root/name,dest)
    shutil.copy2(fw,backup/fw.name)
    try:
        for name,value in {**sources,new:read(here/"src"/"CinemaSync.h")}.items():
            (root/name).write_text(value,encoding="utf-8")
    except Exception:
        for name in sources:shutil.copy2(backup/name,root/name)
        if (root/new).exists():(root/new).unlink()
        raise
    print("Cinema CE 0.4 sync source applied. Backup:",backup)
except (OSError,ValueError) as e:
    raise SystemExit("STOPPED: "+str(e))
