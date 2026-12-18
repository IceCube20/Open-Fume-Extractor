$ErrorActionPreference = 'Stop'
$vc = 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk = 'C:/Program Files (x86)/Windows Kits/10'
$version = '10.0.26100.0'
$env:INCLUDE = "$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB = "$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
$build = "$PSScriptRoot/../build-checks/p4-event-native"
New-Item -ItemType Directory -Force -Path $build | Out-Null
foreach ($mode in @('normal', 'assertions', 'profiler')) {
  $extra = @()
  if ($mode -eq 'assertions') { $extra += '/DLV_USE_ASSERT_OBJ=1' }
  if ($mode -eq 'profiler') { $extra += '/DLV_USE_PROFILER=1' }
  & "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /WX /O2 @extra "/I$PSScriptRoot/event_stubs" "$PSScriptRoot/test_p4_event_fast_path.cpp" "/Fo$build/" "/Fe$build/$mode.exe"
  if ($LASTEXITCODE -ne 0) { throw "Event fast-path build failed: $mode" }
  & "$build/$mode.exe"
  if ($LASTEXITCODE -ne 0) { throw "Event fast-path regression: $mode" }
}
