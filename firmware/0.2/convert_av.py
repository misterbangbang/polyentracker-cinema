#!/usr/bin/env python3
"""Turn a local video into Cinema's TCV plus a sample-ready mono PCM sidecar."""
import argparse, pathlib, os, shutil, struct, subprocess, sys, tempfile, wave

def main():
    p=argparse.ArgumentParser()
    p.add_argument("input",type=pathlib.Path)
    p.add_argument("output",type=pathlib.Path,help="Output .tcv file; .wav created beside it")
    p.add_argument("--fps",type=int,default=10)
    p.add_argument("--seconds",type=float)
    a=p.parse_args()
    if a.output.suffix.lower()!=".tcv": p.error("Output must end in .tcv")
    wav=a.output.with_suffix(".wav")
    if a.output.exists() or wav.exists():p.error("Output already exists; choose a fresh name")
    a.output.parent.mkdir(parents=True,exist_ok=True)
    ff=shutil.which("ffmpeg")
    if not ff:p.error("FFmpeg must be installed and on PATH")
    with tempfile.TemporaryDirectory(dir=a.output.parent) as tmp:
        tmp=pathlib.Path(tmp)
        video=tmp/"video.tcv"; pcm=tmp/"audio.raw"; side=tmp/"audio.wav"
        cmd=[sys.executable,str(pathlib.Path(__file__).with_name("convert_video.py")),str(a.input),str(video),"--fps",str(a.fps)]
        if a.seconds is not None: cmd+=["--seconds",str(a.seconds)]
        subprocess.run(cmd,check=True)
        with video.open("rb") as f: magic,w,h,fps,reserved,frames=struct.unpack("<4sHHHHI",f.read(16))
        samples=frames*44100//fps; n=samples*2
        if n>0x7fffffff-44:raise ValueError("Audio exceeds 2 GB")
        subprocess.run([ff,"-nostdin","-v","error","-i",str(a.input),"-map","0:a:0","-vn",
            "-ac","1","-ar","44100","-t",str(frames/fps),"-c:a","pcm_s16le","-f","s16le",str(pcm)],check=True)
        with wave.open(str(side),"wb") as wv,pcm.open("rb") as src:
            wv.setnchannels(1);wv.setsampwidth(2);wv.setframerate(44100)
            left=n
            while left:
                chunk=src.read(min(left,65536))
                if not chunk:chunk=b"\0"*min(left,65536)
                wv.writeframesraw(chunk);left-=len(chunk)
        os.replace(video,a.output)
        try:os.replace(side,wav)
        except Exception:
            a.output.unlink();raise
        print("Video and audio created:",a.output,wav)
if __name__=="__main__":main()
