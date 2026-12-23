#!/usr/bin/env python3
"""Apply Cinema to a clean Polyend Tracker CE v1.1.1 source tree."""
from pathlib import Path
import hashlib, json, shutil, subprocess, sys
here=Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit("Usage: python apply_ce.py PATH_TO_TRACKER_CE")
root=Path(sys.argv[1]).resolve()
def change(s,a,b):
    if s.count(a)!=1: raise ValueError("Unexpected CE source: "+repr(a[:100]))
    return s.replace(a,b,1)
def read(p): return p.read_text(encoding="utf-8")
def sha(s): return hashlib.sha256(s.encode("utf-8")).hexdigest()
try:
    expected=json.loads(read(here/"source_sha256.json"))
    sources={name:read(root/name) for name in expected}
    for name,value in sources.items():
        if sha(value)!=expected[name]:
            raise ValueError(name+" is not pristine CE v1.1.1; no changes made")
    h="core/interface/infoViewer/infoViewer.h"
    f="core/interface/infoViewer/fInfoViewer.cpp"
    img="core/libs/NewDisplay/img.cpp"
    style="core/libs/NewDisplay/displayStructs.h"
    browser="core/interface/fileManager/FileManagerModule.cpp"
    s=sources[h]
    s=change(s,"    static bool isViewableFile(const char* name);","""    static bool isViewableFile(const char* name);
    static bool isCinemaFile(const char* name);
    bool cinemaMode = false;
    void cinemaButton(uint8_t button);
    void cinemaSeek(int seconds);
    void cinemaToggle();""")
    s=change(s,"  private:\n    bool loadAnsiFont", """  private:
    void* cinemaFile = nullptr;
    uint32_t cinemaFrames=0, cinemaDue=0, cinemaShown=0, cinemaNext=0,
             cinemaTarget=0, cinemaLoaded=0;
    uint16_t cinemaFps=0;
    uint8_t cinemaFront=0;
    bool cinemaPlaying=false, cinemaLoading=false, cinemaPending=false, cinemaValid=false;
    char cinemaStatus[40]{};
    void startCinema();
    void updateCinema();
    void closeCinemaFile();
    void cinemaLabels();
    void cinemaError(const char* reason);
    bool loadAnsiFont""")
    sources[h]=s
    s=sources[f]
    s=change(s,'#include "AnsiRenderer.h"','#include "AnsiRenderer.h"\n#include "CinemaFormat.h"')
    s=change(s,"static void functLeft()\n{","static void functLeft()\n{\n    if (IV->cinemaMode) { IV->cinemaSeek(-5); return; }")
    s=change(s,"static void functRight()\n{","static void functRight()\n{\n    if (IV->cinemaMode) { IV->cinemaSeek(5); return; }")
    s=change(s,"    value = interfaceGlobals.invertValForList ? -value : value;","    value = interfaceGlobals.invertValForList ? -value : value;\n    if (IV->cinemaMode) { IV->cinemaSeek(clamp(int(value), -10, 10)); return; }")
    s=change(s,"    if (button == interfaceButton0)\n","    if (IV->cinemaMode) { IV->cinemaButton(button); return; }\n\n    if (button == interfaceButton0)\n")
    s=change(s,"    return isImageFile(name) || isAnsiFile(name) || isTextFile(name);","    return isImageFile(name) || isAnsiFile(name) || isTextFile(name) || isCinemaFile(name);")
    s=change(s,"[](const char* name) { return isViewableFile(name); },","[](const char* name) { return isViewableFile(name) && !isCinemaFile(name); },")
    s=change(s,"    scanSiblingFiles();\n    showDefaultScreen();\n    setDefaultScreenFunct();\n    refreshCurrentFile();","""    cinemaMode = isCinemaFile(initialFileName);
    if (cinemaMode)
    {
        filesCount=0;
        ansiActive=ansiNeedsBlit=false;
        showDefaultScreen();
        setDefaultScreenFunct();
        ip->setButtonObj(interfaceButton1, functActionButton);
        ip->setButtonObj(interfaceButton4, functActionButton);
        ip->setButtonObj(interfaceButtonPlay, buttonPress, []() { IV->cinemaToggle(); });
        startCinema();
        return;
    }
    scanSiblingFiles();
    showDefaultScreen();
    setDefaultScreenFunct();
    refreshCurrentFile();""")
    s=change(s,"void cInfoViewer::stop()\n{","void cInfoViewer::stop()\n{\n    closeCinemaFile();\n    cinemaMode=false;")
    s=change(s,"void cInfoViewer::update()\n{","void cInfoViewer::update()\n{\n    if (cinemaMode) { updateCinema(); return; }")
    s+='\n#include "CinemaViewer.inc"\n'
    sources[f]=s
    sources[style]=change(sources[style],"    controlStyleLimitTextWidth = (1 << 29),","    controlStyleLimitTextWidth = (1 << 29),\n    controlStyleCinema = (1u << 30),")
    sources[img]=change(sources[img],"    int16_t x = posX, y = posY;","""    if (style & controlStyleCinema)
    {
        // 320x180 RGB332 scaled 2x in the FT812, no CPU scaling or framebuffer copy.
        API_SAVE_CONTEXT();
        API_COLOR(0xffffff);
        API_CMD_SETBITMAP(value, RGB332, 320, 180);
        API_BITMAP_SIZE(NEAREST, BORDER, BORDER, 640 & 511, 360);
        API_BITMAP_SIZE_H(640 >> 9, 0);
        API_BITMAP_TRANSFORM_A(128);
        API_BITMAP_TRANSFORM_E(128);
        API_BEGIN(BITMAPS);
        API_VERTEX2F(posX, posY);
        API_END();
        API_RESTORE_CONTEXT();
        return;
    }

    int16_t x = posX, y = posY;""")
    sources[browser]=change(sources[browser],'            display.setControlText(label[2], "View");','            display.setControlText(label[2], cInfoViewer::isCinemaFile(p.browserData.browserList[pos]) ? "Cinema" : "View");')
    sources["version.mk"]=change(sources["version.mk"],"ORIGINAL_VER_BETA  := false","ORIGINAL_VER_BETA  := true")
    newfiles={f"core/interface/infoViewer/{name}":read(here/"src"/name) for name in ("CinemaFormat.h","CinemaViewer.inc")}
    if any((root/name).exists() for name in newfiles): raise ValueError("Cinema files already exist")
    backup=root.parent/(root.name+"-CE-1.1.1-CINEMA-backup")
    if backup.exists(): raise ValueError("Backup already exists; preserve it before retry")
    backup.mkdir()
    for name in sources:
        dest=backup/name; dest.parent.mkdir(parents=True,exist_ok=True); shutil.copy2(root/name,dest)
    written=[]
    try:
        for name,value in {**sources,**newfiles}.items():
            written.append(name); (root/name).write_text(value,encoding="utf-8")
    except Exception:
        for name in written:
            if name in sources: shutil.copy2(backup/name,root/name)
            elif (root/name).exists(): (root/name).unlink()
        raise
    print("CINEMA CE source applied successfully.")
    print("Original CE files saved in:",backup)
    print("Build with: make -j4 original BUILD_TAG=cinema1")
    print("Do not flash until build and memory checks pass.")
except (OSError,ValueError) as e:
    raise SystemExit("STOPPED: "+str(e))
