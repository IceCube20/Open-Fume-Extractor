@echo off
setlocal
set "PYTHON="
for %%V in (313 312 311) do (
  if not defined PYTHON if exist "%LocalAppData%\Programs\Python\Python%%V\python.exe" set "PYTHON=%LocalAppData%\Programs\Python\Python%%V\python.exe"
)
if not defined PYTHON (
  echo Python 3.11 oder neuer wird benoetigt.
  pause
  exit /b 1
)
echo Installiert den Espressif-Decoder von PyPI nur in diesen Tool-Ordner.
echo Bestehende Python- und Arduino-Installationen werden nicht geaendert.
choice /m "Jetzt herunterladen und installieren"
if errorlevel 2 exit /b 0
"%PYTHON%" -m pip install --target "%~dp0.decoder" --requirement "%~dp0requirements.txt"
if errorlevel 1 (
  echo Installation fehlgeschlagen.
) else (
  echo Fertig. Start-OFE-Crash-Viewer.cmd oeffnen.
)
pause
