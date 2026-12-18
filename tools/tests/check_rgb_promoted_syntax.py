"""Compile both normal RGB sketches with the reviewed trial SDK flags; no link/flash."""
import argparse
import json
from pathlib import Path
import subprocess
from check_display_board_syntax import ROOT, current_source


def check(board):
    p4 = board == 'p4'
    name = 'DisplayModule_P4_800x480' if p4 else 'DisplayModule_800x480'
    cached_name = 'DisplayP4TimingTrial' if p4 else 'DisplayRgbRenderTrial'
    cache = ROOT / ('tools/tests/build-checks/p4-timing-trial/build' if p4 else
                    'tools/tests/build-checks/rgb-render-trial/build')
    folder = ROOT / 'Module' / name
    entries = json.loads((cache / 'compile_commands.json').read_text())
    entry = next(item for item in entries if Path(item['file']).name == cached_name + '.ino.cpp')
    output = ROOT / 'tools/tests/build-checks/rgb-production-syntax' / board
    output.mkdir(parents=True, exist_ok=True)
    source = output / (name + '.cpp')
    source.write_text(current_source(folder, name, cache, cached_name), encoding='utf-8')
    command = [entry['arguments'][0], '-fsyntax-only', '-I' + str(folder), '-I' + str(folder / 'src')]
    skip = False
    for argument in entry['arguments'][1:]:
        if skip:
            skip = False
        elif argument == '-o':
            skip = True
        elif argument.startswith('@') and Path(argument[1:].strip('"')).name == 'build_opt.h':
            command.append('@' + str(folder / 'build_opt.h'))
        elif argument not in ('-c', '-MMD', entry['file']):
            command.append(argument)
    subprocess.run(command + [str(source)], check=True, cwd=ROOT, timeout=180)
    if p4:
        subprocess.run(command + ['-DOFE_P4_PPA=0', '-DOFE_P4_PPA_IMG=0', str(source)],
                       check=True, cwd=ROOT, timeout=180)
    print('PASS: normal ' + name + ' with actual reviewed SDK/compiler flags' +
          (' (PPA image and software modes)' if p4 else ''), flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('board', choices=('s3', 'p4'))
    check(parser.parse_args().board)
