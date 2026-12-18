$ErrorActionPreference = 'Stop'
$vc = 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk = 'C:/Program Files (x86)/Windows Kits/10'
$version = '10.0.26100.0'
$env:INCLUDE = "$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB = "$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
$root = (Resolve-Path "$PSScriptRoot/../../..").Path
$build = "$root/tools/tests/build-checks/p4-phase-native"
New-Item -ItemType Directory -Force -Path $build | Out-Null
$python = "$env:LOCALAPPDATA/Programs/Python/Python313/python.exe"
& $python "$root/tools/tests/test_p4_phase_trial.py" --emit-header "$build/P4PhaseRecorder.h"
if ($LASTEXITCODE -ne 0) { throw 'Phase recorder generation failed' }
& "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /WX /O2 "/I$build" "/I$PSScriptRoot/phase_stubs" "$PSScriptRoot/test_p4_phase_wrappers.cpp" "/Fo$build/" "/Fe$build/phase.exe"
if ($LASTEXITCODE -ne 0) { throw 'Phase wrapper native build failed' }
& "$build/phase.exe"
if ($LASTEXITCODE -ne 0) { throw 'Phase wrapper native regression' }
