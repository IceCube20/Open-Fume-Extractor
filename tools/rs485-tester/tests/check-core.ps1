$ErrorActionPreference='Stop'
$build=Join-Path $PSScriptRoot '.build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$vc='C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk='C:/Program Files (x86)/Windows Kits/10'
$version='10.0.26100.0'
$env:INCLUDE="$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB="$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
Push-Location $PSScriptRoot
try {
  & "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /W3 /O2 measurement-core-test.cpp "/Fo$build/measurement-core-test.obj" "/Fe$build/measurement-core-test.exe"
  if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
  & "$build/measurement-core-test.exe"
  exit $LASTEXITCODE
} finally {Pop-Location}
