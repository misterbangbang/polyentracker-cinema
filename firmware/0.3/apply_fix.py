#!/usr/bin/env python3
from pathlib import Path
from datetime import datetime
import hashlib,json,shutil,sys
here=Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit("Usage: python -X utf8 apply_fix.py PATH_TO_TRACKERCE")
root=Path(sys.argv[1]).resolve()
def read(p): return p.read_text(encoding="utf-8")
def change(s,a,b):
    if s.count(a)!=1: raise ValueError("Unexpected CE source: "+a[:80])
    return s.replace(a,b,1)
try:
    expected=json.loads(read(here/"fix_sha256.json"))
    sources={name:read(root/name) for name in expected}
    for name,value in sources.items():
        if hashlib.sha256(value.encode("utf-8")).hexdigest()!=expected[name]:
            raise ValueError(name+" differs from Cinema CE 0.2; no changes made")
    for name in sources:
        sources[name]=read(here/"src"/Path(name).name)
    f="core/interface/projectEditor/fProjEdit.cpp"
    g="core/interface/projectEditor/gProjEdit.cpp"
    sources[f]=change(read(root/f),"    ip->setButtonObj(interfaceButton7, buttonPress, functOpenFileManager);",
      """#ifndef PLATFORM_IMX
    ip->setButtonObj(interfaceButton6, buttonPress, []() { infoViewer.openCinemaBrowser(&projectEditor); });
#endif
    ip->setButtonObj(interfaceButton7, buttonPress, functOpenFileManager);""")
    sources[g]=change(read(root/g),'    display.setControlText(label[6], "");\n    display.setControlText(label[7], "File");',
      """#ifndef PLATFORM_IMX
    display.setControlText(label[6], "Cinema");
#else
    display.setControlText(label[6], "");
#endif
    display.setControlText(label[7], "File");""")
    fw=root/"build"/"PolyendTracker_CE_1.1.1b.ptf"
    if not fw.is_file(): raise ValueError("Existing compiled firmware missing; no changes made")
    backup=root.parent/("TRACKER_CINEMA_CE_0.2_BACKUP_"+datetime.now().strftime("%Y%m%d_%H%M%S"))
    backup.mkdir()
    for name in sources:
        dest=backup/name;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(root/name,dest)
    shutil.copy2(fw,backup/fw.name)
    try:
        for name,value in sources.items(): (root/name).write_text(value,encoding="utf-8")
    except Exception:
        for name in sources:shutil.copy2(backup/name,root/name)
        raise
    print("Cinema CE 0.3 source applied. Backup:",backup)
except (OSError,ValueError) as e:
    raise SystemExit("STOPPED: "+str(e))
