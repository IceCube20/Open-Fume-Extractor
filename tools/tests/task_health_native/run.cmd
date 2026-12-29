@echo off
setlocal
for %%I in ("%~dp0..\..\..") do set "ROOT=%%~fI"
set "BUILD=%ROOT%\tools\tests\build-checks\task-health-native"
set "VC=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207"
set "SDK=C:\Program Files (x86)\Windows Kits\10"
set "INCLUDE=%VC%\include;%SDK%\Include\10.0.26100.0\ucrt;%SDK%\Include\10.0.26100.0\shared;%SDK%\Include\10.0.26100.0\um"
set "LIB=%VC%\lib\x64;%SDK%\Lib\10.0.26100.0\ucrt\x64;%SDK%\Lib\10.0.26100.0\um\x64"
if not exist "%BUILD%" mkdir "%BUILD%"
"%VC%\bin\Hostx64\x64\cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /O2 /I"%ROOT%\OpenFumeExtractorMaster\OpenFumeExtractorMCU_S3\src" "%~dp0test_policy.cpp" /Fo"%BUILD%\policy.obj" /Fe"%BUILD%\policy.exe"
if errorlevel 1 exit /b 1
"%BUILD%\policy.exe"
if errorlevel 1 exit /b 1
"%VC%\bin\Hostx64\x64\cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /O2 /DOFE_CRASH_DIAGNOSTICS_ENABLE=1 /I"%~dp0stubs" /I"%ROOT%\OpenFumeExtractorMaster\OpenFumeExtractorMCU_S3\src" "%~dp0test_registry.cpp" "%~dp0test_registration_other.cpp" /Fo"%BUILD%/" /Fe"%BUILD%\registry.exe"
if errorlevel 1 exit /b 1
"%BUILD%\registry.exe"
if errorlevel 1 exit /b 1
for %%D in (0 1) do (
  "%VC%\bin\Hostx64\x64\cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /O2 /DOFE_CRASH_DIAGNOSTICS_ENABLE=%%D /I"%~dp0stubs" /I"%ROOT%\OpenFumeExtractorMaster\OpenFumeExtractorMCU_S3\src" "%~dp0test_diagnostics.cpp" /Fo"%BUILD%\diagnostics-%%D.obj" /Fe"%BUILD%\diagnostics-%%D.exe"
  if errorlevel 1 exit /b 1
  "%BUILD%\diagnostics-%%D.exe"
  if errorlevel 1 exit /b 1
)
python "%ROOT%\tools\tests\usb_storage_native\extract_transfer.py"
if errorlevel 1 exit /b 1
for %%T in (test_transfer test_upload_route test_sd_drive test_census) do (
  "%VC%\bin\Hostx64\x64\cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /O2 /I"%ROOT%\OpenFumeExtractorMaster\OpenFumeExtractorMCU_S3\src" /I"%ROOT%\tools\tests\build-checks\usb-storage-native" "%ROOT%\tools\tests\usb_storage_native\%%T.cpp" /Fo"%BUILD%\%%T.obj" /Fe"%BUILD%\%%T.exe"
  if errorlevel 1 exit /b 1
  "%BUILD%\%%T.exe"
  if errorlevel 1 exit /b 1
)
"%VC%\bin\Hostx64\x64\cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /O2 /I"%ROOT%\tools\tests\master_runtime_native\worker_stubs" "%ROOT%\tools\tests\master_runtime_native\test_mqtt_worker.cpp" /Fo"%BUILD%\mqtt-worker.obj" /Fe"%BUILD%\mqtt-worker.exe"
if errorlevel 1 exit /b 1
"%BUILD%\mqtt-worker.exe"
if errorlevel 1 exit /b 1
