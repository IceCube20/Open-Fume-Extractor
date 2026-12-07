"""Run actual audio policy and synthesis on the native compiler."""
import os
from pathlib import Path
import subprocess
from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/mcu-audio-native'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10'); version = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{version}/ucrt', sdk/f'Include/{version}/shared', sdk/f'Include/{version}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{version}/ucrt/x64', sdk/f'Lib/{version}/um/x64'))
    exe = OUT / 'audio.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
                    '/I'+str(ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'),
                    str(ROOT/'tools/tests/mcu_audio_native.cpp'), '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True)
    src = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
    web = (src/'WebAudio.inc.h').read_text(encoding='utf-8-sig')
    config = (src/'WebConfig.inc.h').read_text(encoding='utf-8-sig')
    helpers = '\n'.join(function(config, name) for name in ('json_value_pos', 'json_section'))
    helpers += '\n' + (src/'WebAudioClipUi.h').read_text(encoding='utf-8-sig')
    helpers += '\n' + web[web.index('static const char* const audio_keys'):web.index('static bool audio_update_busy')]
    helpers += '\n' + web[web.index('#define OFE_AUDIO_STYLE'):web.rindex('\n#endif')]
    (OUT/'audio_web_fixture.h').write_text(helpers, encoding='utf-8')
    web_exe = OUT/'audio_web.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
                    '/DCONFIG_IDF_TARGET_ESP32P4=1', '/I'+str(OUT), '/I'+str(src),
                    '/I'+str(ROOT/'tools/tests/settings_store_native/stubs'),
                    str(ROOT/'tools/tests/mcu_audio_web_native.cpp'), str(src/'MasterSettingsStore.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(web_exe)], env=env, check=True)
    subprocess.run([str(web_exe), str(OUT)], check=True)
    audio = (src/'MasterAudio.inc.h').read_text(encoding='utf-8-sig')
    (OUT/'audio_tick_fixture.h').write_text(function(audio, 'master_audio_tick'), encoding='utf-8')
    boot_exe = OUT/'audio_boot.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
                    '/I'+str(OUT), '/I'+str(src), str(ROOT/'tools/tests/mcu_audio_boot_native.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(boot_exe)], env=env, check=True)
    for mode in ('enabled', 'disabled', 'muted', 'updating'):
        subprocess.run([str(boot_exe), mode], check=True)
    (OUT/'audio_unsigned_fixture.h').write_text(function(web, 'audio_unsigned'), encoding='utf-8')
    clip_exe = OUT/'audio_clips.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W4',
                    '/DCONFIG_IDF_TARGET_ESP32P4=1', '/I'+str(OUT), '/I'+str(src),
                    '/I'+str(ROOT/'tools/tests/mcu_audio_clip_stubs'),
                    str(ROOT/'tools/tests/mcu_audio_clips_native.cpp'), str(src/'MasterAudioClips.cpp'),
                    '/Fo'+str(OUT)+'/', '/Fe'+str(clip_exe)], env=env, check=True)
    subprocess.run([str(clip_exe)], check=True)


if __name__ == '__main__':
    main()
