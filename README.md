# Polyend Tracker Cinema — CE 0.5 estable / 0.6 experimental

Proyecto independiente para **Polyend Tracker Original (MK66)**, basado en [Tracker Community Edition v1.1.1](https://github.com/polyend/tracker-ce/tree/v1.1.1). Reproductor de vídeo y audio en el propio Tracker, sin necesidad de ordenador durante la reproducción.

**Estado:** Cinema 0.5 compilada en Windows y probada con éxito en el hardware por el propietario; prueba AVI sintética y conversión/reproducción de un vídeo real confirmadas. Se conserva 0.4 como punto de recuperación. Proyecto experimental: no probado en Plus/Mini ni certificada la reproducción de largometrajes completos.

## Cinema 0.6 — captura de audio AVI (candidato a prueba)

[Parche 0.6 e instrucciones](firmware/0.6/LEEME_CINEMA_06.txt). Añade REC / End REC en AVI con PCM, captura por intervalo mientras se reproduce y exportación WAV incremental a /Samples/Cinema. Sin límite fijo de 5 s. Conserva la función Sample de TCV + WAV. La extracción PCM, cabeceras WAV y aplicación del parche se verificaron en pruebas nativas; **pendiente compilación ARM y prueba física**. La 0.5 sigue siendo la recuperación probada. No cambiar de módulo ni apagar durante el guardado.

## Vídeo en el Tracker (0.5)

- File → Cinema → seleccionar el AVI → Open → Play (imagen y sonido).
- AVI clásico RIFF, MJPEG baseline 320 × 180, hasta 15 FPS enteros, fotogramas de hasta 60000 bytes; PCM mono 44,1 kHz, 16 bits.
- Los controles de Cinema permiten pausa, parada, reinicio, volumen y navegación; búsquedas lejanas pueden tardar.
- Conserva el soporte TCV + WAV de la versión 0.4. La captura Sample de esa modalidad no se extiende aún a AVI.
- No reproduce MP4/H.264/AAC directamente. No todos los AVI son compatibles.

## Conversor para Windows

Abrir [converter/ABRIR_CONVERSOR.cmd](converter/ABRIR_CONVERSOR.cmd). Requiere Python 3 con Tkinter, FFmpeg y ffprobe (instalación opcional mediante INSTALAR_FFMPEG.cmd). Seleccionar vídeo, carpeta Cinema de la tarjeta y calidad; recomendamos 15 FPS y prueba de 60 s inicialmente. Convierte MP4 y demás entradas compatibles con FFmpeg a AVI adecuado. No añade marcas de agua ni números. Funciona sin internet tras instalar dependencias.

Si se acerca al límite de 900 MB, el conversor divide en segmentos de 10 minutos; la selección de cada segmento es manual por ahora. No modifica el firmware ni sobrescribe películas previas.

## Fuentes y compilación

Los parches son incrementales; usar exactamente CE v1.1.1, no OpenTracker ni otra revisión. Las huellas de fuente se comprueban antes de aplicar y se crean copias de seguridad. Las versiones 0.2–0.5 esperan la compilación anterior; **compilar cada etapa antes de aplicar la siguiente**.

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

Detenerse ante cualquier error. Revisar la memoria y salida de compilación. Salida: build/PolyendTracker_CE_1.1.1b.ptf. En la SD, la versión 0.4 se llamó PolyendTrackerCEc111.ptf y la 0.5 PolyendTrackerCEd111.ptf. Guardar proyectos, respaldar la SD, mantener el firmware oficial de recuperación y conservar ambos PTF separados; no desconectar alimentación al actualizar. CE requiere su contenido /System correspondiente. No se incluye aquí el PTF compilado en el PC del propietario.

## Historial

| Versión | Cambio |
|---|---|
| 0.1 | Vídeo TCV |
| 0.2 | Audio WAV y captura de muestra |
| 0.3 | Explorador Cinema |
| 0.4 | Play audiovisual y sincronización — respaldo funcional |
| 0.5 | AVI/MJPEG con PCM integrado — prueba real confirmada |
| 0.6 | REC/End REC para AVI y exportación WAV — candidato pendiente de prueba física |

Documentación técnica original en cada carpeta de firmware; sus notas de validación reflejan el estado al crear cada parche, antes de las pruebas posteriores en hardware. Los clips sintéticos originales se conservaron en los ZIP de entrega; no forman parte del repositorio de fuentes.

## Licencia y créditos

No es un producto oficial Polyend. Se conserva la [licencia Polyend Tracker CE](LICENSE-Polyend-CE.txt) y sus restricciones, incluidas las relativas a clones comerciales integrales y plugins propietarios. Agradecimientos a Polyend y a la comunidad CE por las fuentes.
