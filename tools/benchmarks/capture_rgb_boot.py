"""Capture a short, explicitly requested USB serial boot log; never flash."""
import argparse
import time
import serial

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--port', required=True)
parser.add_argument('--seconds', type=float, default=22)
parser.add_argument('--reset', action='store_true')
args = parser.parse_args()
if not 1 <= args.seconds <= 120:
    parser.error('--seconds must be between 1 and 120')

connection = serial.Serial(port=None, baudrate=115200, timeout=0.25)
connection.dtr = False
connection.rts = False
connection.port = args.port
try:
    for attempt in range(10):
        try:
            connection.open()
            break
        except serial.SerialException:
            if attempt == 9:
                raise
            time.sleep(0.3)
    if args.reset:
        connection.rts = True
        time.sleep(0.15)
        connection.rts = False
    stop = time.monotonic() + args.seconds
    while time.monotonic() < stop:
        data = connection.read(connection.in_waiting or 1)
        if data:
            print(data.decode('utf-8', errors='replace'), end='', flush=True)
finally:
    connection.close()
