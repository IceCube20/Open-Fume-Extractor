param([string]$Python = 'python')
$ErrorActionPreference = 'Stop'
$Python = (Get-Command $Python).Source
$vc = 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk = 'C:/Program Files (x86)/Windows Kits/10'
$version = '10.0.26100.0'
$cmakeBase = 'C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake'
$build = Join-Path $env:TEMP 'ofe-jbc-detail-ui'
$env:INCLUDE = "$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB = "$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
$env:PATH = "$vc/bin/Hostx64/x64;$sdk/bin/$version/x64;$env:PATH"
$boards = @('DisplayModule_320x480','DisplayModule_ST7796_320x480','DisplayModule_800x480','DisplayModule_P4_800x480')
$targets = @($boards | ForEach-Object { "fan_motion_$_" })
& "$cmakeBase/CMake/bin/cmake.exe" -S $PSScriptRoot -B $build -G Ninja "-DCMAKE_MAKE_PROGRAM=$cmakeBase/Ninja/ninja.exe" -DCMAKE_BUILD_TYPE=Release "-DLVGL_PATH=$env:USERPROFILE/Documents/Arduino/libraries/lvgl" "-DOFE_PYTHON=$Python"
if ($LASTEXITCODE) { throw 'Fan test configuration failed' }
& "$cmakeBase/CMake/bin/cmake.exe" --build $build --target @targets --parallel 2
if ($LASTEXITCODE) { throw 'Fan test build failed' }
foreach ($target in $targets) {
    & "$build/$target.exe"
    if ($LASTEXITCODE) { throw "Fan animation regression: $target" }
}
