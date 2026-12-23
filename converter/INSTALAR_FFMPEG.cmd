@echo off
chcp 65001 >nul
echo Este paso es opcional: instala FFmpeg desde el catalogo de Windows.
echo Necesita internet. No modifica la SD ni el firmware.
where winget >nul 2>&1
if errorlevel 1 (
  echo WinGet no esta disponible. Descarga FFmpeg desde https://ffmpeg.org/download.html
  pause
  exit /b 1
)
choice /C SN /M "Instalar FFmpeg ahora"
if errorlevel 2 exit /b
winget install --id Gyan.FFmpeg --exact --source winget
if errorlevel 1 (
  echo La instalacion no se completo. Revisa el mensaje anterior.
  pause
  exit /b 1
)
echo Cierra esta ventana y vuelve a abrir ABRIR_CONVERSOR.cmd.
pause
