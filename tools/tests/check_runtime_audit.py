"""Run the project's bounded native runtime regressions. No builds are flashed."""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
CHECKS = (
    'check_module_ota_native.py',
    'check_serial_runtime_native.py',
    'check_display_list_native.py',
    'check_local_bus_native.py',
    'check_local_uart_tx_native.py',
    'check_module_edge_native.py',
    'check_fanio_led_native.py',
    'check_jbc_usb_native.py',
    'check_display_mailbox_native.py',
    'check_display_detail_exchange_native.py',
    'check_status_snapshots_native.py',
    'check_display_reliability_native.py',
    'check_wifi_order_native.py',
    'check_wifi_send_native.py',
)


def main():
    for name in CHECKS:
        print('\n=== ' + name + ' ===', flush=True)
        subprocess.run([sys.executable, str(ROOT/'tools/tests'/name)], cwd=ROOT, check=True, timeout=240)
    print('\nPASS: all runtime audit native regression suites; target link/hardware checks are separate', flush=True)


if __name__ == '__main__':
    main()
