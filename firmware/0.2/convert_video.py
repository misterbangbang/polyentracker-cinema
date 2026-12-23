#!/usr/bin/env python3
"""Convert a local video to fixed-size TCV1 RGB332 frames; no audio in v0.1."""
import argparse, os, shutil, struct, subprocess, tempfile
from pathlib import Path
WIDTH,HEIGHT=320,180
FRAME=WIDTH*HEIGHT
def main():
    p=argparse.ArgumentParser()
    p.add_argument("input",type=Path); p.add_argument("output",type=Path)
    p.add_argument("--fps",type=int,default=10)
    p.add_argument("--seconds",type=float)
    a=p.parse_args()
    if not 1<=a.fps<=15:p.error("fps must be 1..15")
    if a.seconds is not None and a.seconds<=0:p.error("seconds must be positive")
    if not a.input.is_file():p.error("input file not found")
    if a.input.resolve()==a.output.resolve() or a.output.exists():p.error("output already exists")
    ff=shutil.which("ffmpeg")
    if not ff:p.error("FFmpeg must be installed and on PATH")
    a.output.parent.mkdir(parents=True,exist_ok=True)
    fd,tmp=tempfile.mkstemp(dir=a.output.parent,suffix=".part"); os.close(fd)
    try:
        cmd=[ff,"-nostdin","-v","error","-i",str(a.input)]
        if a.seconds:cmd+=["-t",str(a.seconds)]
        cmd+=["-an","-vf",f"fps={a.fps},scale={WIDTH}:{HEIGHT}:force_original_aspect_ratio=decrease,pad={WIDTH}:{HEIGHT}:(ow-iw)/2:(oh-ih)/2,setsar=1,format=rgb8","-c:v","rawvideo","-threads:v","1","-f","rawvideo","-"]
        with open(tmp,"wb+") as f:
            f.write(b"\0"*16)
            proc=subprocess.Popen(cmd,stdout=subprocess.PIPE)
            try:
                while True:
                    data=proc.stdout.read(1024*1024)
                    if not data:break
                    f.write(data)
                    if f.tell()>0x7fffffff:raise ValueError("Video exceeds 2 GB: split into shorter clips")
                if proc.wait():raise RuntimeError("FFmpeg failed")
            finally:
                if proc.poll() is None:proc.kill();proc.wait()
                proc.stdout.close()
            size=f.tell()-16
            if size<=0 or size%FRAME:raise ValueError("Incomplete frames")
            frames=size//FRAME
            f.seek(0);f.write(struct.pack("<4sHHHHI",b"TCV1",WIDTH,HEIGHT,a.fps,0,frames))
        os.replace(tmp,a.output)
        print(f"{frames} frames, {a.fps} fps, {frames/a.fps:.1f} s")
    finally:
        if os.path.exists(tmp):os.unlink(tmp)
if __name__=="__main__":main()
