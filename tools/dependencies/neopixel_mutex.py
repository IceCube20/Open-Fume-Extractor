"""Recognize the reviewed Adafruit NeoPixel 1.15.6 ESP-IDF5 mutex correction.

Default CLI is read-only. No installed dependency is silently modified.
"""
import argparse
from pathlib import Path

BEFORE = '''          log_e("Failed to init RMT TX mode on pin %d", pin);
          return;'''
AFTER = '''          log_e("Failed to init RMT TX mode on pin %d", pin);
          xSemaphoreGive(show_mutex);
          return;'''


def corrected(source):
    if source.count(AFTER) == 1 and BEFORE not in source:
        return source
    if source.count(BEFORE) != 1 or AFTER in source:
        raise ValueError('Unknown NeoPixel RMT failure path; manual review required')
    return source.replace(BEFORE, AFTER, 1)


def load(library):
    properties = dict(line.split('=', 1) for line in
        (library/'library.properties').read_text(encoding='utf-8').splitlines() if '=' in line)
    if properties.get('name') != 'Adafruit NeoPixel' or properties.get('version') != '1.15.6':
        raise ValueError('Only the reviewed Adafruit NeoPixel 1.15.6 is supported')
    return (library/'esp.c').read_text(encoding='utf-8')


def idf5_code(source):
    # Extract the installed IDF5 implementation, not a rewritten test duplicate.
    start = source.index('static SemaphoreHandle_t show_mutex = NULL;')
    end = source.index('\n#else\n', start)
    result = source[start:end]
    if 'void espShow(' not in result or 'void espInit()' not in result:
        raise ValueError('Unknown NeoPixel IDF5 implementation')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    args = parser.parse_args()
    source = load(args.library)
    fixed = corrected(source)
    if source != fixed:
        raise SystemExit('PATCH REQUIRED: add xSemaphoreGive(show_mutex) immediately before the RMT-init failure return in esp.c')
    print('PASS: reviewed NeoPixel RMT-init failure releases show_mutex')


if __name__ == '__main__':
    main()
