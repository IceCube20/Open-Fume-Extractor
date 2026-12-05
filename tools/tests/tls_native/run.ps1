param([string]$MbedTls = "$env:TEMP/ofe-mbedtls-3.6.6")
$ErrorActionPreference='Stop'
$vc='C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207'
$sdk='C:/Program Files (x86)/Windows Kits/10'
$version='10.0.26100.0'
$build=Join-Path $env:TEMP 'ofe-tls-native'
New-Item -ItemType Directory -Force $build | Out-Null
$env:INCLUDE="$vc/include;$sdk/Include/$version/ucrt;$sdk/Include/$version/shared;$sdk/Include/$version/um"
$env:LIB="$vc/lib/x64;$sdk/Lib/$version/ucrt/x64;$sdk/Lib/$version/um/x64"
python "$PSScriptRoot/extract.py" "$build/generated_identity.inc.h"
if($LASTEXITCODE){throw 'Certificate extraction failed'}
$startupProfiles=@(
  @{Name='neither'; Flags=@('/DEXPECT_TICKETS=0')},
  @{Name='mbedtls-only'; Flags=@('/DEXPECT_TICKETS=0','/DCONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS=1')},
  @{Name='esp-tls-only'; Flags=@('/DEXPECT_TICKETS=0','/DCONFIG_ESP_TLS_SERVER_SESSION_TICKETS=1')},
  @{Name='both'; Flags=@('/DEXPECT_TICKETS=1','/DCONFIG_ESP_TLS_SERVER_SESSION_TICKETS=1','/DCONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS=1')},
  @{Name='esp-tls-disabled'; Flags=@('/DEXPECT_TICKETS=0','/DCONFIG_ESP_TLS_SERVER_SESSION_TICKETS=0','/DCONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS=1')}
)
foreach($profile in $startupProfiles){
  $flags=$profile.Flags
  $executable="$build/test_startup-$($profile.Name).exe"
  & "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /O2 /W3 @flags "/I$build" "$PSScriptRoot/test_startup.cpp" "/Fo$build/" "/Fe$executable"
  if($LASTEXITCODE){throw "HTTPS startup native build failed: $($profile.Name)"}
  & $executable
  if($LASTEXITCODE){throw "HTTPS startup native tests failed: $($profile.Name)"}
}
& "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /O2 /W3 /MD "/I$MbedTls/include" "/I$build" "$PSScriptRoot/test_identity.cpp" "$MbedTls/build/library/Release/mbedx509.lib" "$MbedTls/build/library/Release/mbedcrypto.lib" bcrypt.lib "/Fo$build/" "/Fe$build/test_identity.exe"
if($LASTEXITCODE){throw 'Certificate native build failed'}
& "$build/test_identity.exe" $build
if($LASTEXITCODE){throw 'Certificate native tests failed'}
& "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /O2 /W3 "/I$PSScriptRoot/../master_runtime_native/buffer_stubs" "$PSScriptRoot/test_relay.cpp" "/Fo$build/" "/Fe$build/test_relay.exe"
if($LASTEXITCODE){throw 'Relay native build failed'}
& "$build/test_relay.exe"
if($LASTEXITCODE){throw 'Relay native tests failed'}
& "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /O2 /W3 "/I$PSScriptRoot/../master_runtime_native/buffer_stubs" "/I$build" "$PSScriptRoot/test_mqtt.cpp" "/Fo$build/" "/Fe$build/test_mqtt.exe"
if($LASTEXITCODE){throw 'MQTT native build failed'}
& "$build/test_mqtt.exe"
if($LASTEXITCODE){throw 'MQTT native tests failed'}
& "$vc/bin/Hostx64/x64/cl.exe" /nologo /EHsc /std:c++17 /utf-8 /O2 /W3 "/I$PSScriptRoot/sdk_stubs" "$PSScriptRoot/test_proxy.cpp" "/Fo$build/" "/Fe$build/test_proxy.exe"
if($LASTEXITCODE){throw 'SDK proxy native build failed'}
& "$build/test_proxy.exe"
if($LASTEXITCODE){throw 'SDK proxy native tests failed'}
