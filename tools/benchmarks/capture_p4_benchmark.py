"""Capture explicit P4 benchmarks on one serial connection; no reset or flash."""
import argparse
import contextlib
from pathlib import Path
import re
import time
import serial

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--port', required=True)
parser.add_argument('--mode', choices=('on', 'off'), required=True)
parser.add_argument('--firmware', choices=('1.0.35RC-PhaseTrial', '1.0.36RC-TileTrial', '1.0.37RC-EventTrial'),
                    default='1.0.35RC-PhaseTrial')
parser.add_argument('--tiles', type=int, action='append', choices=(60, 64, 68, 72, 76, 80),
                    help='Repeat for an ordered comparison on the same connection')
parser.add_argument('--events', action='append', choices=('on', 'off'),
                    help='Repeat for an event fast-path comparison on the same connection')
parser.add_argument('--log', type=Path, required=True)
parser.add_argument('--observe-seconds', type=int, default=0, choices=range(0, 121),
                    metavar='0..120', help='Keep capturing after the complete report')
args = parser.parse_args()
if args.tiles is not None and args.firmware != '1.0.36RC-TileTrial':
    parser.error('--tiles requires the explicitly selected TileTrial firmware')
if args.events is not None and args.firmware != '1.0.37RC-EventTrial':
    parser.error('--events requires the explicitly selected EventTrial firmware')
connection = serial.Serial(port=None, baudrate=115200, timeout=0.25)
connection.dtr = False
connection.rts = False
connection.port = args.port

with contextlib.ExitStack() as stack:
    log = stack.enter_context(args.log.open('w', encoding='utf-8'))
    # Retry only opening the port, never a command or a failed benchmark.
    for attempt in range(10):
        try:
            connection.open()
            break
        except serial.SerialException:
            if attempt == 9:
                raise
            time.sleep(0.3)
    stack.callback(connection.close)

    def wait_for(marker, seconds):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            line = connection.readline().decode('utf-8', errors='replace')
            if not line:
                continue
            print(line, end='', flush=True)
            log.write(line)
            log.flush()
            if 'P4 BENCH:' in line or 'finish benchmark/update' in line or 'GUI busy' in line:
                raise RuntimeError('Display rejected the benchmark command; no automatic retry/reset')
            if any(marker in line for marker in ('P4 TILES: unavailable', 'P4 TILES: not ready',
                                                 'P4 TILES: runtime memory', 'P4 TILES: RGB acquisition',
                                                 'P4 EVENTS: RGB acquisition')):
                raise RuntimeError('Display rejected tile selection; no benchmark started')
            if marker in line:
                return line
        raise TimeoutError('No complete P4 benchmark response: ' + marker)

    def send(command):
        connection.write(command.encode('ascii') + b'\n')
        connection.flush()

    connection.reset_input_buffer()
    send('status')
    status = wait_for('STATUS FW=', 5)
    if 'FW=' + args.firmware + ' ' not in status:
        raise RuntimeError('Expected the explicitly approved P4 phase-test firmware; no benchmark started')
    sequence = [('tiles', value) for value in args.tiles] if args.tiles else (
        [('events', value) for value in args.events] if args.events else [('none', None)])
    for number, (control, value) in enumerate(sequence, 1):
        heading = f'P4 CAPTURE: run={number} requested-{control}={value}\n'
        print(heading, end='', flush=True)
        log.write(heading)
        if control == 'tiles':
            send('rgbtiles ' + str(value))
            wait_for('P4 TILES: active=' + str(value) + ' ', 5)
        elif control == 'events':
            send('p4events ' + value)
            wait_for('P4 EVENTS selection=' + value + ' ', 5)
        send('rgbtiming ' + args.mode)
        wait_for('P4 TIME selection=' + args.mode, 5)
        send('rgbbench')
        wait_for('DISPLAY BENCHMARK STARTED:', 5)
        result = wait_for('DISPLAY BENCHMARK:', 30)
        if control == 'events':
            report = wait_for('P4 EVENTS: enabled=', 5)
            if ('enabled=' + ('1' if value == 'on' else '0') + ' ') not in report:
                raise RuntimeError('Event mode changed during benchmark; comparison invalid')
        wait_for('RGB COPY:', 5)
        deadline = time.monotonic() + args.observe_seconds
        restart_seen = False
        while time.monotonic() < deadline:
            line = connection.readline().decode('utf-8', errors='replace')
            if line:
                print(line, end='', flush=True)
                log.write(line)
                log.flush()
                if any(marker in line for marker in ('APP SERIAL ONLINE:', 'rst:0x',
                                                     'Guru Meditation Error', 'Stack canary', 'assert failed')):
                    restart_seen = True
        if args.observe_seconds:
            send('status')
            after = wait_for('STATUS FW=', 5)
            initial_uptime = re.search(r' uptime=(\d+)s', status)
            final_uptime = re.search(r' uptime=(\d+)s', after)
            if initial_uptime and final_uptime and int(final_uptime[1]) < int(initial_uptime[1]):
                restart_seen = True
            status = after
        if restart_seen:
            raise RuntimeError('Restart/panic observed; full log retained, do not treat as a stable benchmark')
        if '0.0 LVGL fps' in result:
            raise RuntimeError('Unusable zero-FPS benchmark; original timing report retained for diagnosis')
        print('PASS: complete P4 benchmark captured; not a long-run stability approval; timing selection remains ' + args.mode, flush=True)
