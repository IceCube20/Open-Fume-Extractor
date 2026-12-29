@echo off
setlocal
for %%V in (313 312 311) do (
  if exist "%LocalAppData%\Programs\Python\Python%%V\pythonw.exe" (
    start "" "%LocalAppData%\Programs\Python\Python%%V\pythonw.exe" "%~dp0crash_viewer.py"
    exit /b 0
  )
)
where py >nul 2>nul
if not errorlevel 1 (
  py -3 "%~dp0crash_viewer.py"
  if errorlevel 1 pause
  exit /b
)
echo Python 3.11 oder neuer mit Tkinter wird benoetigt.
pause
