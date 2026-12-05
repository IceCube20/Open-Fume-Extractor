"""Create an isolated, local-only diagnostic sketch; never overwrite an existing folder."""
import argparse
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NAMES = {'s3': 'OpenFumeExtractorMCU_S3', 'p4': 'OpenFumeExtractorMCU_P4', 'poe': 'OpenFumeExtractorMCU_P4_POE'}


def expected_files(board):
    source = ROOT/'OpenFumeExtractorMaster'/NAMES[board]
    files = {}
    for path in sorted(source.rglob('*')):
        relative = path.relative_to(source)
        if any(part.startswith('.') or part in ('build', 'data', '__pycache__') for part in relative.parts):
            continue
        if path.is_file() and path.suffix.lower() in ('.ino', '.h', '.hpp', '.cpp', '.c', '.s', '.csv'):
            files[relative.as_posix()] = path.read_bytes()
    options = (source/'build_opt.h').read_text(encoding='utf-8-sig')
    if 'OFE_CRASH_DIAGNOSTICS_ENABLE' in options:
        raise ValueError('Source already overrides crash diagnostics; review build_opt.h first')
    if 'OFE_WEB_HTTPS_ENABLE' in options:
        raise ValueError('Source overrides HTTPS; review build_opt.h before creating the HTTP diagnostic sketch')
    files['build_opt.h'] = (options.rstrip()+'\n-DOFE_CRASH_DIAGNOSTICS_ENABLE=1\n-DOFE_WEB_HTTPS_ENABLE=0\n').encode()
    if NAMES[board]+'.ino' not in files:
        raise ValueError('Missing source sketch')
    for relative, data in files.items():
        if relative.endswith('.ino') and b'MasterTaskHealth.inc.h' not in data:
            raise ValueError('Shared sketch is stale; run prepare_master_p4.py first')
    return files


def prepare(board, check=False):
    files = expected_files(board)
    config = files['src/MasterBuildConfig.h'].decode('utf-8-sig')
    parts = [re.search(r'^#define[ \t]+MASTER_FW_'+part+r'[ \t]+(\d+)[ \t]*\r?$', config, re.M)
             for part in ('MAJOR', 'MINOR', 'PATCH')]
    if not all(parts):
        raise ValueError('Missing diagnostic firmware version')
    version = '.'.join(part[1] for part in parts)
    dest = ROOT/'tools/tests/build-checks'/('crash-'+version+'-'+board)/NAMES[board]
    if not dest.resolve().is_relative_to((ROOT/'tools/tests/build-checks').resolve()):
        raise ValueError('Destination is outside build checks')
    manifest = {
        'test_only': True, 'publish': False, 'board': board,
        'firmware': version,
        'private_config_present': any('privateconfig' in name.lower() for name in files),
        'files': {name: hashlib.sha256(data).hexdigest() for name, data in files.items()},
    }
    if check:
        for name, data in files.items():
            if (dest/name).read_bytes() != data:
                raise ValueError('Stale diagnostic file: '+name)
        if json.loads((dest/'crash-diagnostics-manifest.json').read_text()) != manifest:
            raise ValueError('Diagnostic manifest differs')
    else:
        if dest.exists():
            raise ValueError('Diagnostic destination exists; use --check or retain it and choose a new reviewed location')
        for name, data in files.items():
            target = dest/name
            if not target.resolve().is_relative_to(dest.resolve()):
                raise ValueError('Unsafe source path')
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        (dest/'crash-diagnostics-manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    return dest/(NAMES[board]+'.ino')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--board', choices=NAMES, required=True)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    try:
        sketch = prepare(args.board, args.check)
    except (ValueError, OSError) as error:
        parser.exit(1, str(error)+'\n')
    print('PASS: diagnostic sketch verified' if args.check else 'Prepared local-only diagnostic sketch; NOT built or flashed:')
    print(sketch)
    print('This folder can contain private board configuration. Do not publish it.')


if __name__ == '__main__':
    main()
