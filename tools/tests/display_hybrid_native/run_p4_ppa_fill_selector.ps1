$ErrorActionPreference = 'Stop'
$vc = 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk = 'C:/Program Files (x86)/Windows Kits/10'
$version = '10.0.26100.0'
$env:INCLUDE = "$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB = "$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
$build = Join-Path $PSScriptRoot '../build-checks/p4-ppa-fill-native'
New-Item -ItemType Directory -Force -Path $build | Out-Null
foreach ($test in @('test_p4_ppa_fill_selector', 'test_p4_timing_recorder')) {
  & "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /WX /O2 "/I$PSScriptRoot/ppa_fill_stubs" "$PSScriptRoot/$test.cpp" "/Fo$build/" "/Fe$build/$test.exe"
  if ($LASTEXITCODE -ne 0) { throw "P4 native build failed: $test" }
  & "$build/$test.exe"
  if ($LASTEXITCODE -ne 0) { throw "P4 native regression: $test" }
}
foreach ($ppa in @(0,1)) {
  & "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /W4 /WX /O2 "/DOFE_P4_PPA=$ppa" "/I$PSScriptRoot/ppa_fill_stubs" "$PSScriptRoot/test_p4_fill_production.cpp" "/Fo$build/" "/Fe$build/production-fill-$ppa.exe"
  if ($LASTEXITCODE -ne 0) { throw 'Production fill selector native build failed' }
  & "$build/production-fill-$ppa.exe"
  if ($LASTEXITCODE -ne 0) { throw 'Production fill selector regression' }
}
