$ErrorActionPreference = 'Stop'
$vc = 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk = 'C:/Program Files (x86)/Windows Kits/10'
$version = '10.0.26100.0'
$env:INCLUDE = "$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB = "$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
$root = (Resolve-Path "$PSScriptRoot/../../..").Path
$build = "$root/tools/tests/build-checks/rgb-page-flip"
New-Item -ItemType Directory -Force -Path $build | Out-Null
foreach ($mode in @(0, 1, 2, 3)) {
  $deferred = [int]($mode -gt 0)
  $scheduled = [int]($mode -ge 2)
  $pipelined = [int]($mode -eq 3)
  $exe = "$build/test_rgb_page_flip_$mode.exe"
  & "$vc/bin/Hostx64/x64/cl.exe" /nologo /W4 /WX /EHsc /std:c++17 /Od "/DOFE_RGB_DEFERRED_SYNC=$deferred" "/DOFE_RGB_SCHEDULED_SYNC=$scheduled" "/DOFE_RGB_PIPELINED_SYNC=$pipelined" "/I$PSScriptRoot/page_flip_stubs" "$PSScriptRoot/test_rgb_page_flip.cpp" "/Fo$build/" "/Fe$exe" /link /INCREMENTAL:NO
  if ($LASTEXITCODE -ne 0) { throw 'Page flip native build failed' }
  & $exe
  if ($LASTEXITCODE -ne 0) { throw 'Page flip regression failed' }
}
$exe = "$build/test_rgb_deferred_rows.exe"
& "$vc/bin/Hostx64/x64/cl.exe" /nologo /W4 /WX /EHsc /std:c++17 /O2 "$PSScriptRoot/test_rgb_deferred_rows.cpp" "/Fo$build/" "/Fe$exe" /link /INCREMENTAL:NO
if ($LASTEXITCODE -ne 0) { throw 'Deferred damage native build failed' }
& $exe
if ($LASTEXITCODE -ne 0) { throw 'Deferred damage regression failed' }
