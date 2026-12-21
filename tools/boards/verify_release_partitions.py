"""Check actual MCU merged-image partitions against the selected source CSV."""
import argparse
import csv
import hashlib
from pathlib import Path
import struct

RECORD = struct.Struct('<HBBII16sI')
TABLE_OFFSET = 0x8000
TABLE_BYTES = 0x1000
MD5_MARKER = b'\xeb\xeb' + b'\xff' * 14


def number(value):
    value = value.strip()
    if value[-1:].upper() in ('K', 'M'):
        return int(value[:-1], 0) * (1024 if value[-1:].upper() == 'K' else 1024**2)
    return int(value, 0)


def load_csv(path):
    result = {}
    types = {'app': 0, 'data': 1}
    data_types = {'ota': 0, 'nvs': 2, 'coredump': 3, 'spiffs': 0x82}
    with path.open(encoding='utf-8-sig', newline='') as stream:
        rows = csv.reader(line for line in stream if line.strip() and not line.lstrip().startswith('#'))
        for row in rows:
            name, kind, subtype, offset, size = (v.strip() for v in row[:5])
            if name in result:
                raise ValueError('Duplicate CSV partition: ' + name)
            kind = types[kind] if kind in types else number(kind)
            if kind == 0 and subtype.startswith('ota_'):
                subtype = 0x10 + int(subtype[4:])
            elif kind == 1 and subtype in data_types:
                subtype = data_types[subtype]
            else:
                subtype = number(subtype)
            flags = 0
            for flag in (row[5].strip().split(':') if len(row) > 5 else []):
                if flag:
                    flags |= {'encrypted': 1, 'readonly': 2}[flag]
            result[name] = (kind, subtype, number(offset), number(size), flags)
    return result


def load_binary(table):
    result = {}
    for pos in range(0, min(len(table), 0xC00), RECORD.size):
        chunk = table[pos:pos+RECORD.size]
        if len(chunk) != RECORD.size:
            raise ValueError('Truncated partition record')
        if chunk[:16] == MD5_MARKER:
            if hashlib.md5(table[:pos], usedforsecurity=False).digest() != chunk[16:]:
                raise ValueError('Partition table checksum mismatch')
            return result
        magic, kind, subtype, offset, size, label, flags = RECORD.unpack(chunk)
        if magic != 0x50AA:
            raise ValueError('Invalid partition table or missing checksum')
        name = label.split(b'\0', 1)[0].decode('utf-8')
        if not name or name in result:
            raise ValueError('Invalid or duplicate binary partition label')
        result[name] = (kind, subtype, offset, size, flags)
    raise ValueError('Partition table checksum missing')


def verify(partitions, app, merged, flash_bytes):
    expected = load_csv(partitions)
    with merged.open('rb') as stream:
        stream.seek(TABLE_OFFSET)
        actual = load_binary(stream.read(TABLE_BYTES))
        if actual != expected:
            raise ValueError('Merged partition table differs from source CSV: ' + str(partitions))
        previous_end = TABLE_OFFSET + TABLE_BYTES
        for name, (kind, subtype, offset, size, flags) in sorted(actual.items(), key=lambda item: item[1][2]):
            if size <= 0 or offset < previous_end or offset + size > flash_bytes:
                raise ValueError('Partition overlaps or exceeds flash: ' + name)
            if offset % (0x10000 if kind == 0 else 0x1000) or size % 0x1000:
                raise ValueError('Unaligned partition: ' + name)
            previous_end = offset + size
        slots = [value for value in actual.values() if value[0] == 0 and value[1] in (0x10, 0x11)]
        if len(slots) != 2 or {value[1] for value in slots} != {0x10, 0x11}:
            raise ValueError('Two OTA app slots required')
        if actual.get('app0', (0, 0, 0))[2] != 0x10000:
            raise ValueError('Initial app must start at 0x10000')
        image = app.read_bytes()
        if not image or len(image) > min(value[3] for value in slots):
            raise ValueError('App image does not fit both OTA slots')
        stream.seek(0x10000)
        if stream.read(len(image)) != image:
            raise ValueError('Merged application differs from selected export')
    return min(value[3] for value in slots)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--partitions', type=Path, required=True)
    parser.add_argument('--app', type=Path, required=True)
    parser.add_argument('--merged', type=Path, required=True)
    parser.add_argument('--flash-mib', type=int, choices=(16, 32), required=True)
    args = parser.parse_args()
    try:
        size = verify(args.partitions, args.app, args.merged, args.flash_mib * 1024**2)
    except (ValueError, KeyError) as error:
        parser.exit(1, 'Release partition validation failed: ' + str(error) + '\n')
    print('PASS: merged partition table matches source; both OTA slots fit app; slot bytes=' + str(size))


if __name__ == '__main__':
    main()
