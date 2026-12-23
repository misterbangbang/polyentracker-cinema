"""Cinema Tracker Converter 1.0, Windows GUI + CLI, no extra Python libraries."""
import argparse, json, math, os, queue, re, shutil, struct, subprocess, sys, tempfile, threading, time
from pathlib import Path

APP = Path(__file__).resolve().parent
LIMIT = 900_000_000  # stay below FFmpeg's normal AVI OpenDML rollover
PART_SECONDS = 600
PROFILES = {"Fluida · 15 FPS": (15, 5), "Compacta · 15 FPS": (15, 8), "Ahorro · 10 FPS": (10, 8)}
FLAGS = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
class Cancelled(Exception): pass

def check_cancel(cancel):
    if cancel.is_set(): raise Cancelled("Conversión cancelada.")

def locate_ffmpeg():
    exe = "ffmpeg.exe" if os.name == "nt" else "ffmpeg"
    candidates = [APP/exe, APP/"bin"/exe, APP/"ffmpeg"/"bin"/exe]
    found = shutil.which("ffmpeg")
    if found: candidates.append(Path(found))
    if os.name == "nt":
        candidates += [Path("C:/msys64/ucrt64/bin")/exe, Path("C:/ffmpeg/bin")/exe]
        for base in [Path.home()/"Desktop", Path.home()/"Downloads",Path(os.environ.get("LOCALAPPDATA","C:/"))/"Microsoft"/"WinGet"/"Packages"]:
            if base.is_dir():
                candidates.extend(base.glob("ffmpeg*/bin/"+exe))
                candidates.extend(base.glob("Gyan.FFmpeg*/ffmpeg*/bin/"+exe))
    for p in candidates:
        if p.is_file(): return str(p)
    return ""

def probe_path(ff):
    p=Path(ff)
    b=p.with_name("ffprobe.exe" if p.suffix.lower()==".exe" else "ffprobe")
    if b.is_file(): return str(b)
    raise ValueError("No encuentro ffprobe junto a ffmpeg. Selecciona la carpeta bin de FFmpeg completo.")

def probe(ff, src):
    p=subprocess.run([probe_path(ff),"-v","error","-show_streams","-show_format","-of","json",str(src)],
                     capture_output=True,text=True,encoding="utf-8",errors="replace",creationflags=FLAGS)
    if p.returncode: raise ValueError("No se pudo leer el vídeo: "+p.stderr.strip()[-450:])
    info=json.loads(p.stdout)
    videos=[s for s in info.get("streams",[]) if s.get("codec_type")=="video" and not s.get("disposition",{}).get("attached_pic")]
    if not videos: raise ValueError("El archivo no contiene vídeo.")
    audio=next((s for s in info.get("streams",[]) if s.get("codec_type")=="audio"),None)
    v=videos[0]
    duration=0
    for raw in [v.get("duration"), info.get("format",{}).get("duration")]:
        try:
            d=float(raw)
            if math.isfinite(d) and d>0: duration=d;break
        except (ValueError,TypeError): pass
    if not duration: raise ValueError("No se pudo determinar la duración del vídeo.")
    return duration,v["index"],audio["index"] if audio else None

def safe_name(s):
    s=re.sub(r'[<>:"/\\|?*\x00-\x1f]',"_",s).strip(" .")
    # Keep FAT/Tracker filenames simple; preserve spaces but use ASCII.
    import unicodedata
    s=unicodedata.normalize("NFKD",s).encode("ascii","ignore").decode()
    s=re.sub(r"[^a-zA-Z0-9 _.-]","_",s)[:40].strip(" .")
    if not s:s="Pelicula"
    if re.fullmatch(r"CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9]",s.split(".")[0],re.I):s="_"+s
    return s

def jpeg_ok(b):
    if len(b)<8 or len(b)>60000 or b[:2]!=b"\xff\xd8" or b[-2:]!=b"\xff\xd9":return False
    p=2; baseline=False
    while p+4<=len(b):
        if b[p]!=255:return False
        p+=1
        while p<len(b) and b[p]==255:p+=1
        if p+3>len(b):return False
        m=b[p];p+=1
        if m==0xda:return baseline
        n=int.from_bytes(b[p:p+2],"big")
        if n<2 or p+n>len(b):return False
        if m==0xc0:
            if n<17 or b[p+2]!=8 or int.from_bytes(b[p+3:p+5],"big")!=180 or int.from_bytes(b[p+5:p+7],"big")!=320 or b[p+7]!=3:return False
            baseline=True
        elif 0xc1<=m<=0xcf and m not in (0xc4,0xc8,0xcc):return False
        p+=n
    return False

def verify_avi(path, fps, cancel, progress=lambda x:None):
    """Match the 0.5 firmware's RIFF/stream/JPEG limits; no full file in RAM."""
    size=path.stat().st_size
    if size>=LIMIT:raise ValueError("AVI demasiado grande.")
    with path.open("rb") as f:
        def read(p,n):
            f.seek(p);b=f.read(n)
            if len(b)!=n:raise ValueError("AVI incompleto.")
            return b
        def chunks(start,end):
            p=start
            while p<end:
                if p+8>end:raise ValueError("Bloque AVI truncado.")
                tag,n=struct.unpack("<4sI",read(p,8));d=p+8
                nxt=d+n+(n&1)
                if nxt>end:raise ValueError("Longitud AVI inválida.")
                yield tag,d,n
                p=nxt
        tag,n,form=struct.unpack("<4sI4s",read(0,12))
        if tag!=b"RIFF" or form!=b"AVI " or n+8!=size:raise ValueError("AVI OpenDML o RIFF no compatible.")
        head=None;movi=None
        for tag,d,n in chunks(12,size):
            if tag==b"LIST" and n>=4:
                t=read(d,4)
                if t==b"hdrl":head=(d+4,d+n)
                if t==b"movi":movi=(d+4,d+n)
        if not head or not movi:raise ValueError("AVI sin cabecera o película.")
        ids={}; expected={}; stream=0
        for tag,d,n in chunks(*head):
            if tag!=b"LIST" or n<4 or read(d,4)!=b"strl":continue
            sh=fmt=None
            for k,off,l in chunks(d+4,d+n):
                if k==b"strh" and l>=48:sh=read(off,48)
                if k==b"strf" and l>=16:fmt=read(off,min(l,40))
            if sh is None or fmt is None:raise ValueError("Cabecera de flujo AVI inválida.")
            code=("%02d"%stream).encode();stream+=1
            if sh[:4]==b"vids":
                scale,r=struct.unpack_from("<II",sh,20)
                if len(fmt)<40 or struct.unpack_from("<II",fmt,4)!=(320,180) or fmt[16:20]!=b"MJPG" or not scale or r!=fps*scale or b"video" in expected:raise ValueError("Vídeo incompatible.")
                ids[code+b"dc"]=b"video";expected[b"video"]=struct.unpack_from("<I",sh,32)[0]
            elif sh[:4]==b"auds":
                if struct.unpack_from("<HHIIHH",fmt)!=(1,1,44100,88200,2,16) or struct.unpack_from("<I",sh,44)[0]!=2 or b"audio" in expected:raise ValueError("Audio incompatible.")
                ids[code+b"wb"]=b"audio";expected[b"audio"]=struct.unpack_from("<I",sh,32)[0]*2
            else:raise ValueError("Flujo AVI no admitido.")
        got={b"video":0,b"audio":0}
        for tag,d,n in chunks(*movi):
            check_cancel(cancel)
            kind=ids.get(tag)
            if kind==b"video":
                if n>60000 or not jpeg_ok(read(d,n)):raise ValueError("Fotograma JPEG incompatible o mayor de 60 KB.")
                got[kind]+=1
            elif kind==b"audio":
                if n%2:raise ValueError("Bloque PCM inválido.")
                got[kind]+=n
            elif tag==b"LIST":raise ValueError("AVI con listas internas no generado por el conversor.")
            if got[b"video"]%150==0:progress((d-movi[0])/max(1,movi[1]-movi[0]))
        if b"video" not in expected or not got[b"video"] or any(got[k]!=n for k,n in expected.items()):raise ValueError("Número de fotogramas o audio incompleto.")
        return got[b"video"]/fps,got[b"audio"]>0

def encode(ff, src, dest, start, duration, vi, ai, fps, quality, cancel, progress):
    vf=f"fps={fps},scale=w='max(2,trunc(min(320,180*dar)/2)*2)':h='max(2,trunc(min(180,320/dar)/2)*2)',setsar=1,pad=320:180:(ow-iw)/2:(oh-ih)/2:black"
    cmd=[str(ff),"-hide_banner","-nostdin","-v","error","-progress","pipe:1","-nostats","-ss",f"{start:.6f}","-i",str(src),"-map",f"0:{vi}"]
    if ai is not None:cmd+=["-map",f"0:{ai}","-af","aresample=44100:async=1:first_pts=0,apad","-c:a","pcm_s16le","-ac","1","-ar","44100","-shortest"]
    else:cmd+=["-an"]
    cmd+=["-t",f"{duration:.6f}","-vf",vf,"-c:v","mjpeg","-threads:v","1","-q:v",str(quality),"-huffman","default","-pix_fmt","yuvj420p","-vtag","MJPG","-sn","-dn","-map_metadata","-1","-fs",str(LIMIT-1_000_000),"-f","avi","-y",str(dest)]
    with tempfile.TemporaryFile() as logs:
        p=subprocess.Popen(cmd,stdout=subprocess.PIPE,stderr=logs,text=True,encoding="utf-8",errors="replace",creationflags=FLAGS)
        try:
            for line in p.stdout:
                check_cancel(cancel)
                k,_,v=line.strip().partition("=")
                if k=="out_time_us":
                    try:progress(min(.98,max(0,int(v)/1e6/duration)))
                    except ValueError:pass
            check_cancel(cancel)
            if p.wait():
                logs.seek(0)
                raise ValueError("FFmpeg: "+logs.read().decode("utf-8","replace")[-800:])
        finally:
            if p.poll() is None:
                p.terminate()
                try:p.wait(4)
                except subprocess.TimeoutExpired:p.kill();p.wait()
            if p.stdout:p.stdout.close()
    return dest.stat().st_size

def convert(src,dest_dir,ff,fps=15,quality=5,test_seconds=None,cancel=None,progress=lambda p,s:None):
    cancel=cancel or threading.Event()
    src=Path(src).resolve();dest_dir=Path(dest_dir).resolve()
    if not src.is_file():raise ValueError("Selecciona un archivo de vídeo.")
    if not dest_dir.is_dir():raise ValueError("Selecciona una carpeta de destino existente.")
    if not Path(ff).is_file() and not shutil.which(ff):raise ValueError("FFmpeg no encontrado.")
    duration,vi,ai=probe(ff,src)
    if test_seconds:duration=min(duration,test_seconds)
    name=safe_name(src.stem)+("_PRUEBA" if test_seconds else "")
    if any((dest_dir/(name+s)).exists() for s in [".avi","_01.avi"]):raise ValueError("Ya existe una conversión con ese nombre. Elige otra carpeta o cambia el nombre del archivo original.")
    files=[]
    with tempfile.TemporaryDirectory(prefix="tracker_cinema_") as folder:
        folder=Path(folder)
        # Try a single AVI first. If it approaches the classic RIFF limit,
        # discard it and encode independent ten-minute chunks.
        progress(0,"Convirtiendo película…")
        single=folder/"single.avi"
        size=encode(ff,src,single,0,duration,vi,ai,fps,quality,cancel,lambda x:progress(x*.82,"Convirtiendo película…"))
        if size>=LIMIT-3_000_000:
            single.unlink()
            count=math.ceil(duration/PART_SECONDS)
            if count<2:raise ValueError("El AVI supera el tamaño permitido. Usa el perfil Compacta.")
            for i in range(count):
                check_cancel(cancel)
                d=min(PART_SECONDS,duration-i*PART_SECONDS)
                tmp=folder/("%03d.avi"%i)
                progress(i/count*.82,f"Convirtiendo parte {i+1}/{count}…")
                n=encode(ff,src,tmp,i*PART_SECONDS,d,vi,ai,fps,quality,cancel,lambda x:progress((i+x)/count*.82,f"Convirtiendo parte {i+1}/{count}…"))
                if n>=LIMIT-3_000_000:raise ValueError("Parte demasiado grande. Prueba Compacta.")
                files.append((tmp,dest_dir/f"{name}_{i+1:02d}.avi",d))
        else:files=[(single,dest_dir/(name+".avi"),duration)]
        # Never publish an unvalidated or unintentionally truncated AVI.
        for i,(tmp,target,d) in enumerate(files):
            check_cancel(cancel)
            if target.exists():raise ValueError(f"No se sobrescribirá {target.name}.")
            got,has_audio=verify_avi(tmp,fps,cancel,lambda x:progress(.82+(.1*(i+x)/len(files)),"Verificando compatibilidad…"))
            if got<d-max(1.0,2/fps):raise ValueError(f"El vídeo quedó incompleto: {got:.1f} de {d:.1f} s.")
            if ai is not None and not has_audio:raise ValueError("El audio no se incluyó.")
        required=sum(t.stat().st_size for t,_,_ in files)
        if shutil.disk_usage(dest_dir).free<required:raise ValueError("No hay espacio suficiente en el destino.")
        staged=[];installed=[];done=0
        try:
            for tmp,target,_ in files:
                check_cancel(cancel)
                if target.exists():raise ValueError(f"Ya existe {target.name}.")
                fd,part=tempfile.mkstemp(prefix=".cinema_",suffix=".part",dir=dest_dir)
                part=Path(part);staged.append((part,target))
                with os.fdopen(fd,"wb") as w,tmp.open("rb") as r:
                    while True:
                        check_cancel(cancel)
                        b=r.read(1024*1024)
                        if not b:break
                        w.write(b);done+=len(b)
                        progress(.92+.08*done/required,"Copiando al destino…")
                    w.flush();os.fsync(w.fileno())
                if part.stat().st_size!=tmp.stat().st_size:raise ValueError("Copia incompleta.")
            check_cancel(cancel)
            for part,target in staged:
                if target.exists():raise ValueError(f"Ya existe {target.name}.")
                os.rename(part,target);installed.append(target)
        except Exception:
            for part,target in staged:part.unlink(missing_ok=True)
            for target in installed:target.unlink(missing_ok=True)
            raise
    progress(1,"Conversión terminada")
    return [t for _,t,_ in files]

def gui():
    import tkinter as tk
    from tkinter import ttk,filedialog,messagebox
    import webbrowser
    root=tk.Tk();root.title("Tracker Cinema Converter")
    root.geometry("780x610");root.minsize(700,560)
    bg="#141B24";panel="#1C2632";fg="#F0F5F7";sub="#9DAFBF";accent="#30CFA0"
    root.configure(bg=bg)
    style=ttk.Style(root);style.theme_use("clam")
    style.configure("Cinema.Horizontal.TProgressbar",background=accent,troughcolor="#303D49",bordercolor=panel,lightcolor=accent,darkcolor=accent)
    style.configure("TCombobox",fieldbackground="#293747",background="#293747",foreground=fg,arrowcolor=fg)
    style.map("TCombobox",fieldbackground=[("readonly","#293747")],foreground=[("readonly",fg)])
    root.option_add("*Font","{Segoe UI} 10")
    src=tk.StringVar();dest=tk.StringVar(value="G:/Cinema" if Path("G:/Cinema").is_dir() else "")
    ff=tk.StringVar(value=locate_ffmpeg());profile=tk.StringVar(value=next(iter(PROFILES)))
    mode=tk.StringVar(value="full");status=tk.StringVar(value="Selecciona una película y la carpeta de la tarjeta SD.")
    amount=tk.DoubleVar(value=0);pct=tk.StringVar(value="0 %")
    events=queue.Queue();cancel=threading.Event(); state={"busy":False,"close":False}
    def label(parent,text,**kw):return tk.Label(parent,text=text,bg=kw.pop("bg",panel),fg=kw.pop("fg",fg),anchor="w",**kw)
    def button(parent,text,cmd,primary=False):
        return tk.Button(parent,text=text,command=cmd,bg=accent if primary else "#344556",fg="#10251F" if primary else fg,activebackground="#45DFB4" if primary else "#43566B",activeforeground=fg,relief="flat",bd=0,padx=15,pady=8,cursor="hand2",font=("Segoe UI",10,"bold" if primary else "normal"))
    outer=tk.Frame(root,bg=bg,padx=26,pady=20);outer.pack(fill="both",expand=True)
    label(outer,"TRACKER CINEMA",bg=bg,fg=accent,font=("Segoe UI",10,"bold")).pack(fill="x")
    label(outer,"Converter",bg=bg,font=("Segoe UI",27,"bold")).pack(fill="x")
    label(outer,"AVI / MJPEG  ·  Polyend Tracker Cinema 0.5",bg=bg,fg=sub).pack(fill="x",pady=(0,15))
    fields=tk.Frame(outer,bg=panel,padx=17,pady=12);fields.pack(fill="x")
    fields.columnconfigure(0,weight=1)
    def pick_video():
        value=filedialog.askopenfilename(title="Selecciona tu vídeo",filetypes=[("Vídeos","*.mp4 *.mkv *.avi *.mov *.webm *.m4v *.mpeg *.mpg *.wmv *.m2ts"),("Todos","*.*")])
        if value:src.set(value)
    def pick_dest():
        value=filedialog.askdirectory(title="Elige la carpeta Cinema de tu SD o una carpeta del ordenador")
        if value:dest.set(value)
    def pick_ffmpeg():
        value=filedialog.askopenfilename(title="Selecciona ffmpeg.exe (con ffprobe.exe al lado)",filetypes=[("FFmpeg","ffmpeg.exe ffmpeg"),("Todos","*.*")])
        if value:ff.set(value)
    controls=[]
    for i,(name,var,action) in enumerate([("Película original",src,pick_video),("Carpeta de destino",dest,pick_dest),("FFmpeg",ff,pick_ffmpeg)]):
        label(fields,name,fg=sub).grid(row=i*2,column=0,columnspan=2,sticky="ew",pady=(4,2))
        e=tk.Entry(fields,textvariable=var,bg="#293747",fg=fg,insertbackground=fg,relief="flat",font=("Segoe UI",10));e.grid(row=i*2+1,column=0,sticky="ew",ipady=8,padx=(0,8))
        b=button(fields,"Elegir…",action);b.grid(row=i*2+1,column=1,sticky="ew")
        controls += [e,b]
    if not ff.get():
        get=button(fields,"Obtener FFmpeg",lambda:webbrowser.open("https://ffmpeg.org/download.html"))
        get.grid(row=6,column=0,sticky="w",pady=(5,0));controls.append(get)
    opts=tk.Frame(outer,bg=bg);opts.pack(fill="x",pady=14)
    label(opts,"Calidad",bg=bg,fg=sub).grid(row=0,column=0,sticky="w")
    combo=ttk.Combobox(opts,textvariable=profile,values=list(PROFILES),state="readonly",width=26);combo.grid(row=1,column=0,sticky="w",pady=(3,0));controls.append(combo)
    label(opts,"Duración",bg=bg,fg=sub).grid(row=0,column=1,columnspan=2,sticky="w",padx=(28,0))
    for j,(title,value) in enumerate([("Película completa","full"),("Prueba 60 s","test")]):
        r=tk.Radiobutton(opts,text=title,variable=mode,value=value,bg=bg,fg=fg,selectcolor=panel,activebackground=bg,activeforeground=fg,highlightthickness=0)
        r.grid(row=1,column=j+1,sticky="w",padx=(28 if j==0 else 8,0));controls.append(r)
    label(outer,"320 × 180  ·  PCM mono 44,1 kHz 16 bits  ·  Sin marcas de agua",bg=bg,fg=sub).pack(fill="x",pady=(0,8))
    actions=tk.Frame(outer,bg=bg);actions.pack(fill="x",pady=(4,10))
    def open_dest():
        p=Path(dest.get())
        if not p.is_dir():return
        if os.name=="nt":os.startfile(str(p))
        else:subprocess.Popen(["xdg-open",str(p)])
    def report(p,s):events.put(("progress",p,s))
    def set_busy(b):
        state["busy"]=b; go.configure(state="disabled" if b else "normal");stop.configure(state="normal" if b else "disabled")
        for c in controls:c.configure(state="disabled" if b else ("readonly" if c is combo else "normal"))
    def start():
        if not src.get() or not dest.get() or not ff.get():
            messagebox.showwarning("Faltan datos","Selecciona vídeo, destino y FFmpeg.");return
        cancel.clear();amount.set(0);pct.set("0 %");set_busy(True)
        s,d,f=src.get(),dest.get(),ff.get();fps,q=PROFILES[profile.get()];test=60 if mode.get()=="test" else None
        def worker():
            try:events.put(("done",convert(s,d,f,fps,q,test,cancel,report)))
            except Cancelled as ex:events.put(("cancel",str(ex)))
            except Exception as ex:events.put(("error",str(ex)))
        threading.Thread(target=worker,daemon=True).start()
    go=button(actions,"Convertir y copiar",start,True);go.pack(side="left")
    stop=button(actions,"Cancelar",lambda:(cancel.set(),status.set("Cancelando…")));stop.pack(side="left",padx=8);stop.configure(state="disabled")
    button(actions,"Abrir destino",open_dest).pack(side="right")
    row=tk.Frame(outer,bg=bg);row.pack(fill="x");label(row,"Progreso",bg=bg,fg=sub).pack(side="left");tk.Label(row,textvariable=pct,bg=bg,fg=accent).pack(side="right")
    ttk.Progressbar(outer,style="Cinema.Horizontal.TProgressbar",maximum=100,variable=amount).pack(fill="x",pady=(4,7))
    tk.Label(outer,textvariable=status,bg=bg,fg=sub,anchor="w",wraplength=700,justify="left").pack(fill="x")
    def poll():
        try:
            while True:
                event=events.get_nowait();typ=event[0]
                if typ=="progress":
                    _,p,s=event;amount.set(p*100);pct.set(f"{p*100:.0f} %");status.set(s)
                else:
                    set_busy(False)
                    if state["close"]:root.destroy();return
                    if typ=="done":
                        files=event[1];amount.set(100);pct.set("100 %")
                        status.set(f"Guardado: {len(files)} archivo(s).")
                        extra="\n\nLa película se dividió por el límite AVI. Cinema 0.5 requiere abrir cada parte manualmente." if len(files)>1 else ""
                        messagebox.showinfo("Conversión terminada","\n".join(p.name for p in files)+extra+"\n\nExpulsa la SD correctamente antes de ponerla en el Tracker.")
                    elif typ=="error":status.set("No se pudo completar.");messagebox.showerror("Conversión no completada",event[1])
                    else:status.set(event[1])
        except queue.Empty:pass
        root.after(100,poll)
    def close():
        if state["busy"]:
            if messagebox.askyesno("Cerrar","¿Cancelar la conversión y cerrar?"):
                state["close"]=True;cancel.set();status.set("Cancelando…")
        else:root.destroy()
    root.protocol("WM_DELETE_WINDOW",close);root.after(100,poll);root.mainloop()

if __name__=="__main__":
    if len(sys.argv)==1:gui()
    else:
        p=argparse.ArgumentParser(description="Convertir vídeo al perfil AVI de Tracker Cinema 0.5.")
        p.add_argument("input");p.add_argument("destination");p.add_argument("--ffmpeg",default=locate_ffmpeg())
        p.add_argument("--fps",choices=[10,15],type=int,default=15);p.add_argument("--quality",choices=[5,8],type=int,default=5)
        p.add_argument("--test",action="store_true")
        a=p.parse_args()
        try:
            for path in convert(a.input,a.destination,a.ffmpeg,a.fps,a.quality,60 if a.test else None,progress=lambda p,s:print(f"{p*100:5.1f}% {s}",flush=True)):print(path)
        except (ValueError,OSError,Cancelled) as e:sys.exit(str(e))
