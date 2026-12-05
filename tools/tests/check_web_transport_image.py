"""Check exact source snapshots, HTTPS mode and the real OTA-slot capacity."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
SOURCES = ('MasterBuildConfig.h', 'MasterGlobals.inc.h', 'MasterMqtt.inc.h', 'MqttTlsPolicy.h',
           'OfeWebTls.cpp', 'OfeWebTls.h', 'WebTlsConfig.h', 'WebTlsRelay.h',
           'WebConfig.inc.h', 'WebServer.inc.h', 'WebStatus.inc.h', 'WebUpdate.inc.h', 'MasterCli.inc.h',
           'WebTlsProxy.h', 'MasterRuntimeProfile.h', 'MasterDiagnostics.inc.h', 'WebShell.inc.h', 'WebHttpsPolling.h',
           'MasterSetup.inc.h', 'WebTlsMemory.h', 'MasterSdStorage.h', 'MasterSdStorage.cpp',
           'MasterUsbStorage.cpp', 'MasterUsbStorage.h', 'UsbStoragePolicy.h', 'MasterBoardConfig.h',
           'WebUsbStorage.inc.h', 'WebUsbStorageUi.h', 'WebTransportIcons.h', 'UsbUploadBatch.h',
           'CrashDiagnosticsConfig.h', 'TaskHealthPolicy.h', 'TaskHealthDiagnostics.h', 'MasterTaskHealth.inc.h',
           'MasterLoop.inc.h', 'MqttPublishWorker.h', 'MasterStatusLedService.h', 'MasterUsbMonitor.cpp',
           'OfeP4MasterBle.h', 'OfeDisplayBle.h')
MARKER = b'OFE_HTTPS:v1;port=443;cert=per-device;'
CRASH_MARKER = b'OFE_CRASH_DIAG:v1;sample-ms=5000;heap-ms=30000;tasks=64;'


def snapshot(text):
    return '\n'.join(line for line in text.splitlines() if not line.startswith('#line '))


def verify(build, board, https, crash_diag=False):
    name = {'s3': 'OpenFumeExtractorMCU_S3', 'p4': 'OpenFumeExtractorMCU_P4', 'poe': 'OpenFumeExtractorMCU_P4_POE'}[board]
    sketch = ROOT/'OpenFumeExtractorMaster'/name
    data = (build/(name+'.ino.bin')).read_bytes()
    if len(data) < 24 or data[0] != 0xE9:
        raise ValueError('Not an ESP firmware image')
    chip = struct.unpack_from('<H', data, 12)[0]
    if chip != (9 if board == 's3' else 18):
        raise ValueError('Firmware chip mismatch')
    if data[3] >> 4 != (5 if board == 'poe' else 4):
        raise ValueError('Flash size mismatch')
    if board != 's3' and struct.unpack_from('<HH', data, 15) != ((301, 399) if board == 'poe' else (1, 199)):
        raise ValueError('P4 silicon-revision range mismatch')
    if (MARKER in data) != https:
        raise ValueError('Wrong HTTP/HTTPS build; do not distribute this image')
    if (CRASH_MARKER in data) != crash_diag:
        raise ValueError('Wrong crash-diagnostic mode; diagnostic images are test-only')
    rows = csv.reader(line for line in (build/'partitions.csv').read_text().splitlines()
                      if line.strip() and not line.lstrip().startswith('#'))
    slots = [int(row[4].strip(), 0) for row in rows if len(row) >= 5 and
             row[1].strip() == 'app' and row[2].strip() in ('ota_0', 'ota_1')]
    if len(slots) != 2 or len(data) > min(slots):
        raise ValueError(f'Image {len(data)} B exceeds or lacks two OTA slots: {slots}')
    version = re.search(rb'OFE_FW_SIG:v1;target=MASTER;version=([^;]+);', data)
    if not version:
        raise ValueError('Missing MCU firmware identity')
    for file in SOURCES:
        current = snapshot((sketch/'src'/file).read_text(encoding='utf-8-sig'))
        shared = snapshot((ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'/file).read_text(encoding='utf-8-sig'))
        if current != shared:
            raise ValueError(f'Generated source differs from canonical source: {file}')
        built = snapshot((build/'sketch/src'/file).read_text(encoding='utf-8-sig'))
        if current != built:
            raise ValueError(f'Stale build source: {file}')
    major, minor, patch = [re.search(rf'^#define MASTER_FW_{part} (\d+)$',
        (sketch/'src/MasterBuildConfig.h').read_text(), re.M)[1] for part in ('MAJOR', 'MINOR', 'PATCH')]
    if version[1].decode() not in (f'{major}.{minor}.{patch}RC', f'{major}.{minor}.{patch}RC-Developer'):
        raise ValueError('Stale firmware version')
    return dict(firmware=version[1].decode(), protocol='https' if https else 'http', board=board,
                chip=chip, image_bytes=len(data), ota_slot_bytes=min(slots),
                spare_bytes=min(slots)-len(data), sha256=hashlib.sha256(data).hexdigest(),
                source_snapshots_match=True, hardware_tested=False, crash_diagnostics=crash_diag)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('--board', choices=('s3', 'p4', 'poe'), required=True)
    parser.add_argument('--https', action='store_true')
    parser.add_argument('--crash-diag', action='store_true', help='Require test-only crash diagnostics')
    args = parser.parse_args()
    report = args.build/'web-transport-verification.json'
    failed = dict(verified=False, distribution_allowed=False, board=args.board,
                  requested_protocol='https' if args.https else 'http', hardware_tested=False,
                  error='Verification incomplete')
    report.write_text(json.dumps(failed, indent=2)+'\n', encoding='utf-8')
    try:
        result = verify(args.build, args.board, args.https, args.crash_diag)
    except (ValueError, OSError, TypeError, IndexError) as error:
        failed['error'] = str(error)
        report.write_text(json.dumps(failed, indent=2)+'\n', encoding='utf-8')
        parser.exit(1, 'BLOCKED: '+str(error)+'\n')
    result.update(verified=True, distribution_allowed=not args.crash_diag)
    text = json.dumps(result, indent=2)+'\n'
    report.write_text(text, encoding='utf-8')
    print(text)


if __name__ == '__main__':
    main()
