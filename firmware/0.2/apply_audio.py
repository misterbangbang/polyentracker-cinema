#!/usr/bin/env python3
from pathlib import Path
from datetime import datetime
import hashlib,json,shutil,sys
here=Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit("Usage: python -X utf8 apply_audio.py PATH_TO_TRACKERCE")
root=Path(sys.argv[1]).resolve()
def read(p): return p.read_text(encoding="utf-8")
def change(s,a,b):
    if s.count(a)!=1: raise ValueError("Missing exact Cinema CE 0.1 fragment: "+a[:80])
    return s.replace(a,b,1)
try:
    expected=json.loads(read(here/"source_sha256.json"))
    sources={name:read(root/name) for name in expected}
    for name,value in sources.items():
        if hashlib.sha256(value.encode("utf-8")).hexdigest()!=expected[name]:
            raise ValueError(name+" differs from Cinema CE 0.1; no changes made")
    h="core/interface/infoViewer/infoViewer.h"
    f="core/interface/infoViewer/fInfoViewer.cpp"
    inc="core/interface/infoViewer/CinemaViewer.inc"
    player="core/libs/Audio/play_sd_wav.h"
    sources[h]=change(sources[h],"    void startCinema();","""    char cinemaWavePath[kMaxFilePathLen+1]{};
    char cinemaSamplePath[80]{};
    void* cinemaSampleIn=nullptr;
    void* cinemaSampleOut=nullptr;
    uint32_t cinemaWaveBytes=0,cinemaSampleLeft=0;
    bool cinemaHasAudio=false,cinemaAudioOwned=false,cinemaAudioPending=false,cinemaAudioNotice=false;
    void cinemaFindAudio(const char* path);
    void cinemaStopAudio();
    void cinemaStartAudio(uint32_t frame);
    void cinemaStartSample();
    void cinemaUpdateSample();
    void cinemaEndSample(bool success);
    void startCinema();""")
    sources[f]=change(sources[f],'#include "CinemaFormat.h"','#include "CinemaFormat.h"\n#include "CinemaAudio.h"\n#include "mtAudioEngine.h"')
    sources[f]=change(sources[f],"        ip->setButtonObj(interfaceButton4, functActionButton);","        ip->setButtonObj(interfaceButton4, functActionButton);\n        ip->setButtonObj(interfaceButton5, functActionButton);")
    sources[player]=change(sources[player],"    void stop(void);","""    void stop(void);
    // Single aligned reads from main loop of ISR-owned state; no change to the audio graph.
    uint32_t cinemaPlaybackBytes() const { return *static_cast<const volatile uint32_t*>(&currentPosition); }
    bool cinemaPlaybackActive() const { return *static_cast<const volatile uint8_t*>(&state) != 0; }""")
    sources[inc]=read(here/"src"/"CinemaViewer.inc")
    new="core/interface/infoViewer/CinemaAudio.h"
    if (root/new).exists():raise ValueError("Audio already installed")
    backup=root.parent/("TRACKER_CINEMA_CE_0.1_BACKUP_"+datetime.now().strftime("%Y%m%d_%H%M%S"))
    backup.mkdir()
    for name in sources:
        dest=backup/name;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(root/name,dest)
    firmware=root/"build"/"PolyendTracker_CE_1.1.1b.ptf"
    if firmware.is_file():shutil.copy2(firmware,backup/firmware.name)
    else: raise ValueError("Stable compiled firmware not found; source backup kept, no changes made")
    written=[]
    try:
        for name,value in {**sources,new:read(here/"src"/"CinemaAudio.h")}.items():
            written.append(name);(root/name).write_text(value,encoding="utf-8")
    except Exception:
        for name in written:
            if name in sources:shutil.copy2(backup/name,root/name)
            elif (root/name).exists():(root/name).unlink()
        raise
    print("Cinema CE 0.2 audio source applied. Backup:",backup)
except (OSError,ValueError) as e:
    raise SystemExit("STOPPED: "+str(e))
