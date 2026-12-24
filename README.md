# Polyend Tracker Cinema 0.6

**Video player and audio capture for Polyend Tracker Original (MK66)**  
Independent community project based on [Tracker Community Edition v1.1.1](https://github.com/polyend/tracker-ce/tree/v1.1.1). Free of charge; source code and incremental patches included.

## Download / Descargar

Go to [Releases](https://github.com/misterbangbang/polyentracker-cinema/releases) for the ready-to-install firmware and Windows converter.

| File / Archivo | Purpose / Uso |
|---|---|
| `PolyendTrackerCEe111.ptf` | Ready-to-install Cinema 0.6 firmware for Tracker Original only. |
| `Tracker_Cinema_Converter_Windows.zip` | Windows video converter, including launch script and instructions. |
| Source code | Full patch history and build instructions in this repository. |

**Status / Estado:** Cinema 0.6 was compiled and tested on the owner's physical Tracker Original. Video playback, REC/End REC and saving WAV to SD worked in that test. Not tested on Tracker+ or Mini; full-length movie reliability and performance with different SD cards have not been independently certified.

## Install (no compilation required)

1. Back up the SD card and save your current project. Keep a known-good recovery firmware on the card.
2. Ensure you have the matching CE v1.1.1 SD card `/System` content from the [official Community Edition release](https://github.com/polyend/tracker-ce/releases/tag/v1.1.1). This content is not bundled here.
3. Copy `PolyendTrackerCEe111.ptf` to the SD card's `/Firmware/` directory.
4. Insert the SD card, then open **Config → Firmware → Firmware update**. Select the new PTF and confirm. Do not disconnect power while updating.
5. Open **File → Cinema → select AVI → Open → Play**. The Cinema screen should show version 0.6.

To capture audio, press **REC**, the sixth soft key, during AVI playback. Press **End REC** to finish. The movie continues while the interval is marked and while WAV export proceeds. Wait for **WAV saved** before changing modules, removing the card or powering off. Files are saved in `/Samples/Cinema/` as 44.1 kHz, 16-bit mono PCM WAV. The source audio is extracted directly, so preview volume does not affect the sample. The original 5-second Sample mode for TCV + WAV remains available.

## Install the Windows converter

Extract the converter ZIP, double-click `ABRIR_CONVERSOR.cmd` and select a video and the SD card's `Cinema` folder. Python 3.8+ with Tkinter, FFmpeg and ffprobe are required for conversion; `INSTALAR_FFMPEG.cmd` offers optional WinGet installation. No computer is needed during playback. Internet is not needed after dependencies are installed.

Recommended: 15 FPS and a 60-second test. Compatible files: classic RIFF AVI, baseline MJPEG 320 × 180, 10 or 15 FPS (converter profiles), frame size ≤ 60,000 bytes, mono 44.1 kHz 16-bit PCM. MP4/H.264/AAC and standalone MP3/WAV are not directly played in Cinema 0.6. Longer videos near 900 MB are split into ten-minute parts; selecting parts is manual. Use only material you are entitled to use.

## Instalación en español

1. Guarda tus proyectos y haz copia de seguridad de la tarjeta. Conserva un PTF de recuperación conocido.
2. Comprueba que tienes el contenido `/System` de [CE v1.1.1](https://github.com/polyend/tracker-ce/releases/tag/v1.1.1), no incluido en este repositorio.
3. Copia `PolyendTrackerCEe111.ptf` en la carpeta `Firmware` de la SD. En el Tracker: **Config → Firmware → Firmware update** y selecciona el nuevo archivo. No apagues durante la actualización.
4. En Windows, descomprime el ZIP del conversor y abre `ABRIR_CONVERSOR.cmd`. Requiere Python, FFmpeg y ffprobe. Elige el vídeo y la carpeta `Cinema` de la tarjeta. Recomendado: 15 FPS y prueba de 60 s.
5. En el Tracker: **File → Cinema → selecciona AVI → Open → Play**.
6. Durante la película pulsa **REC** (sexta tecla de pantalla); pulsa **End REC** al terminar. Espera **WAV saved**. Tus muestras estarán en `Samples/Cinema/`, en WAV mono 44,1 kHz, 16 bits. No cambies de módulo mientras guarda.

La prueba física de la captura fue satisfactoria. Esta es una modificación independiente, no un producto oficial Polyend; úsala bajo tu responsabilidad. No instalar en Plus/Mini.

## Fuentes y compilación

Los parches son incrementales; usar exactamente CE v1.1.1, no OpenTracker ni otra revisión. Las huellas de fuente se comprueban antes de aplicar y se crean copias de seguridad. Las versiones 0.2–0.6 esperan la compilación anterior; **compilar cada etapa antes de aplicar la siguiente**.

Desde MSYS2 UCRT64, con repositorio Cinema y CE en carpetas separadas, ejecutar:

```bash
git clone --branch v1.1.1 --depth 1 https://github.com/polyend/tracker-ce.git tracker-ce-cinema
cd tracker-ce-cinema
# Ajustar ruta al ARM GNU Toolchain 10.3-2021.10 instalado:
export ARM_PREFIX="/c/ruta/gcc-arm-none-eabi-10.3-2021.10/bin/arm-none-eabi-"
python -X utf8 ../polyentracker-cinema/firmware/0.1/apply_ce.py .
make -j4 original BUILD_TAG=cinema1 TOOLCHAIN="$ARM_PREFIX"
python -X utf8 ../polyentracker-cinema/firmware/0.2/apply_audio.py .
make clean && make -j4 original BUILD_TAG=cinema2 TOOLCHAIN="$ARM_PREFIX"
python -X utf8 ../polyentracker-cinema/firmware/0.3/apply_fix.py .
make clean && make -j4 original BUILD_TAG=cinema3 TOOLCHAIN="$ARM_PREFIX"
python -X utf8 ../polyentracker-cinema/firmware/0.4/apply_sync.py .
make clean && make -j4 original BUILD_TAG=cinema4 TOOLCHAIN="$ARM_PREFIX"
# Guardar PTF de 0.4 antes de seguir.
python -X utf8 ../polyentracker-cinema/firmware/0.5/apply_avi.py .
make clean && make -j4 original BUILD_TAG=cinema5 TOOLCHAIN="$ARM_PREFIX"
# Guardar PTF de 0.5 antes de probar 0.6.
python -X utf8 ../polyentracker-cinema/firmware/0.6/apply_capture.py .
make clean && make -j4 original BUILD_TAG=cinema6 TOOLCHAIN="$ARM_PREFIX"
```

Detenerse ante cualquier error. Revisar la memoria y salida de compilación. Salida: build/PolyendTracker_CE_1.1.1b.ptf. En la SD, la versión 0.4 se llamó PolyendTrackerCEc111.ptf y la 0.5 PolyendTrackerCEd111.ptf. Guardar proyectos, respaldar la SD, mantener el firmware oficial de recuperación y conservar ambos PTF separados; no desconectar alimentación al actualizar. CE requiere su contenido /System correspondiente. El PTF verificado de Cinema 0.6 se distribuye en Releases.



## Historial / Changelog

| Version | Change |
|---|---|
| 0.1 | TCV video |
| 0.2 | WAV audio and sample capture |
| 0.3 | Cinema browser |
| 0.4 | Synced audio/video playback |
| 0.5 | AVI/MJPEG with integrated PCM, hardware tested |
| 0.6 | AVI REC/End REC and WAV export, hardware tested by owner |

The historical patch notes preserve their original validation state. See the [0.6 technical notes](firmware/0.6/LEEME_CINEMA_06.txt) for developer instructions.

## License and credits / Licencia y créditos

Not an official Polyend product. Distributed free of charge under the [Polyend Tracker CE license](LICENSE-Polyend-CE.txt), including its restrictions on full commercial clones and paid firmware distribution. See the [upstream third-party notices](https://github.com/polyend/tracker-ce/blob/v1.1.1/NOTICE.md). Proprietary factory synth plugins and the official SD System content are not distributed as separate assets here. Thanks to Polyend and the Community Edition contributors.
