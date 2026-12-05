"""Compile actual OTA functions from all seven canonical modules with host IO fakes.

Modbus BEGIN flushes OFF requests for active confirmed/WO-shadow output roles
before Update.begin(), without requiring or claiming a slave ACK/physical OFF.
Never-active/offline profiles skip preflight IO. Pending exchanges have their
existing timeout/quiet-gap handling. Preflight has a 2 s budget, and retains
each OFF until the nonblocking UART reports final hardware drain. Real preflight
failures return BUSY, not a pending handshake.
An OFF-only queue survives abort/budget failure and drains at most one write per
loop tick; normal polling, raw/entity commands and profile mutations are blocked
while OTA or retained safety writes own the local bus.
"""
import os
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/tests/build-checks/module-ota-native'
MODULES = ('FanIoModule', 'FanIoProModule', 'JbcBusModule', 'JbcUsbModule',
           'WellerZeroSmogModule', 'UniversalRs232Module', 'ModbusRtuModule')


def block(source, pattern):
    match = re.search(pattern, source, re.M)
    if not match:
        raise ValueError(pattern)
    start = source.index('{', match.start())
    # Mask comments/literals while retaining offsets, including one-line helpers.
    masked = re.sub(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',
                    lambda m: ' ' * len(m[0]), source)
    depth = 0
    for end in range(start, len(source)):
        depth += (masked[end] == '{') - (masked[end] == '}')
        if depth == 0:
            return source[match.start():end + 1]
    raise ValueError('Unclosed block: ' + pattern)


def function(source, name):
    return block(source, r'^static [^\n]*\b' + name + r'\([^;{}]*\)\s*\{')


def state(source, names):
    return '\n'.join(re.search(r'^static [^\n]*\b' + name + r'(?:\[[^\n]*\])?\s*=?.*;\s*$',
                              source, re.M)[0] for name in names)


def extract(module):
    source = (ROOT / 'Module' / module / (module + '.ino')).read_text(encoding='utf-8-sig')
    prefix = 'rs485' if module in ('JbcBusModule', 'JbcUsbModule') else 'handle'
    names = ['fw_update_buffer_reset', 'fw_update_buffer_flush', 'fw_update_buffer_append',
             'fw_update_abort_local', 'fw_update_touch', 'fw_update_check_timeout']
    globals_ = [re.search(r'^#define FW_UPDATE_WRITE_BUFFER_SIZE \d+', source, re.M)[0],
                state(source, ('fw_update_active', 'fw_update_size', 'fw_update_offset',
                               'fw_update_last_ms', 'FW_UPDATE_TIMEOUT_MS',
                               'fw_update_write_buffer', 'fw_update_write_len'))]
    if module == 'ModbusRtuModule':
        globals_.append(re.search(r'^#define LOCAL_BAUD \d+', source, re.M)[0])
        for name in ('ProfileTimeBase', 'ProfileTimeDisplay', 'ProfileMapMode'):
            globals_.append(block(source, '^enum ' + name + r'\s*:[^{]+\{') + ';')
        globals_.append(block(source, r'^struct ProfileEntity \{') + ';')
        globals_.append(block(source, r'^struct ModbusQueuedWrite \{') + ';')
        globals_.append(state(source, ('PROFILE_ENTITY_MAX', 'profile_entities', 'profile_entity_count',
            'modbus_writes', 'modbus_write_count', 'fw_update_safe_off_writes', 'fw_update_safe_off_count',
            'fw_update_safe_off_failed', 'fw_update_safe_off_tx_pending', 'FW_UPDATE_SAFE_OFF_BUDGET_MS', 'profile_readback_entity_id', 'profile_poll_pause_until_ms',
            'pending_modbus_entity_id', 'pending_modbus_func', 'pending_modbus_ms', 'pending_modbus_slave',
            'pending_modbus_reg', 'pending_modbus_value', 'modbus_recovering', 'modbus_recovery_ms',
            'local_baud', 'modbus_slave', 'rx_packet_len', 'rx_packet_last_ms', 'output_failsafe_active',
            'local_tx_count', 'last_local_tx_ms', 'last_local_tx_text')))
        names += ['str_eq_ci', 'profile_entity_mode', 'profile_entity_readable', 'profile_entity_writable',
                  'profile_clamp_i64', 'profile_inverse_numeric', 'profile_uses_dhm',
                  'modbus_func_code', 'modbus_func_is_read', 'modbus_func_is_write',
                  'entity_write_func_code', 'modbus_queue_write', 'local_send_raw', 'local_tx_service', 'modbus_send_request',
                  'profile_find_entity', 'profile_send_entity', 'profile_output_entity',
                  'profile_entity_bool_active', 'local_rx_idle_gap_ms', 'modbus_response_timeout_ms',
                  'fw_update_prepare_safe_off', 'fw_update_safe_off_tick', 'fw_update_reject_local_mutation']
        frame = function(source, 'handle_frame')
        assert frame.index('fw_update_reject_local_mutation(req)') < frame.index('switch (req.cmd)')
        loop = block(source, r'^void loop\(\)\s*\{')
        assert re.search(r'else\s*\{\s*local_tx_service\(\);\s*localBusPoll\(\);\s*fw_update_safe_off_tick\(\);', loop)
    names += [prefix + '_fw_begin', prefix + '_fw_chunk', prefix + '_fw_end']
    (OUT / 'module_state.inc.h').write_text('\n\n'.join(globals_) + '\n', encoding='utf-8')
    (OUT / 'module_functions.inc.h').write_text('\n\n'.join(function(source, n) for n in names) + '\n', encoding='utf-8')
    return prefix


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10')
    ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{ver}/ucrt', sdk/f'Include/{ver}/shared', sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{ver}/ucrt/x64', sdk/f'Lib/{ver}/um/x64'))
    for module in MODULES:
        prefix = extract(module)
        exe = OUT / (module + '.exe')
        defines = ['/DOTA_BEGIN=' + prefix + '_fw_begin', '/DOTA_CHUNK=' + prefix + '_fw_chunk',
                   '/DOTA_END=' + prefix + '_fw_end', '/DMODULE_NAME="' + module + '"']
        if module == 'ModbusRtuModule':
            defines.append('/DMODBUS_OTA')
        subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8',
            '/W4', '/D_CRT_SECURE_NO_WARNINGS', '/I' + str(OUT), '/I' + str(ROOT/'tools/tests/uart_tx_stubs'), '/I' + str(ROOT/'Module/ModbusRtuModule/src'), *defines,
            str(ROOT/'tools/tests/module_ota_native/test_module_ota.cpp'), '/Fo' + str(OUT) + '/',
            '/Fe' + str(exe)], env=env, check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
