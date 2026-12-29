"""Syntax-check new helpers against installed ESP32/S3/P4 SDKs; no firmware build."""
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[2]
ARDUINO=Path(os.environ['LOCALAPPDATA'])/'Arduino15/packages/esp32'


def main():
    core=ARDUINO/'hardware/esp32/3.3.12'
    for chip,memory,tool,name in (
        ('esp32','qio_qspi','esp-x32/2601/bin/xtensa-esp32-elf-g++.exe','esp32'),
        ('esp32s3','qio_opi','esp-x32/2601/bin/xtensa-esp32s3-elf-g++.exe','esp32s3'),
        ('esp32p4','qio_qspi','esp-rv32/2601/bin/riscv32-esp-elf-g++.exe','esp32p4')):
        sdk=ARDUINO/'tools'/(chip+'-libs')/'3.3.12'
        command=[str(ARDUINO/'tools'/tool),'@'+str(sdk/'flags/cpp_flags'),'@'+str(sdk/'flags/defines'),
                 '-iprefix',str(sdk/'include')+'/', '@'+str(sdk/'flags/includes'),
                 '-I'+str(sdk/memory/'include'),'-I'+str(core/'cores/esp32'),'-I'+str(core/'variants'/name),
                 '-I'+str(ROOT/'Module/FanIoModule/src'),'-DARDUINO=10607','-DARDUINO_ARCH_ESP32',
                 '-DARDUINO_USB_CDC_ON_BOOT=0','-DESP32','-DF_CPU=240000000L',
                 '-fsyntax-only',str(ROOT/'tools/tests/node_diagnostics_sdk.cpp')]
        subprocess.run(command,check=True)
        print('PASS: actual '+chip+' 3.3.12 SDK diagnostics API/header syntax')


if __name__=='__main__':main()
