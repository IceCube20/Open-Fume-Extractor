param([string]$MbedTls="$env:TEMP/ofe-mbedtls-3.6.6")
$ErrorActionPreference='Stop'
$vc='C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk='C:/Program Files (x86)/Windows Kits/10'
$version='10.0.26100.0'
$cmake='C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
$build=Join-Path $env:TEMP 'ofe-tls-memory-native'
New-Item -ItemType Directory -Force $build | Out-Null
& $cmake -S $MbedTls -B "$build/cmake" -G 'Visual Studio 17 2022' -A x64 -DENABLE_TESTING=OFF -DENABLE_PROGRAMS=OFF '-DCMAKE_C_FLAGS=/DMBEDTLS_PLATFORM_MEMORY'
if($LASTEXITCODE){throw 'Memory-profile Mbed TLS configure failed'}
& $cmake --build "$build/cmake" --config Release --target mbedtls --parallel 3
if($LASTEXITCODE){throw 'Memory-profile Mbed TLS build failed'}
$env:INCLUDE="$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB="$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
& "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /O2 /W3 /MD /DMBEDTLS_PLATFORM_MEMORY "/I$MbedTls/include" "/I$PSScriptRoot/memory_stubs" "$PSScriptRoot/test_memory.cpp" "$build/cmake/library/Release/mbedtls.lib" "$build/cmake/library/Release/mbedx509.lib" "$build/cmake/library/Release/mbedcrypto.lib" bcrypt.lib "/Fo$build/" "/Fe$build/test_memory.exe"
if($LASTEXITCODE){throw 'Production memory-policy native test build failed'}
& "$build/test_memory.exe" "$env:TEMP/ofe-tls-native"
if($LASTEXITCODE){throw 'Production memory-policy native test failed'}
