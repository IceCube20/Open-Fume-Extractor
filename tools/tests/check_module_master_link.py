"""Exercise the real receive prologues and heartbeat handlers of all 11 modules."""
import os
from pathlib import Path
import subprocess

from display_ui_invariants import function

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'
OUT = ROOT / 'tools/tests/build-checks/module-master-link'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    fixture = r'''
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdint>
static uint32_t clock_ms=100;
uint32_t millis() { return clock_ms; }
#include "bus/Rs485PeripheralBus.h"
#include "OfeStatusLed.h"
#include "OfeConnectionMonitor.h"
#include "NodeCliProtocol.h"
using namespace jbc_rs485;
namespace jbc_rs485 {
uint32_t get_u32_le(const uint8_t* p) {return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
}
static constexpr uint32_t OFE_STATUS_LED_MASTER_TIMEOUT_MS=8000;
struct DisplayModuleDetail {};
struct DisplayStatusExchange {struct TransportGuard {TransportGuard(int&,uint32_t* = nullptr){}};};
template<class T> struct OfeDisplayDetailExchange {struct TransportGuard {TransportGuard(int&,bool,uint32_t* = nullptr){}};};
struct OfeDisplayTransportDiagnostics {enum {StatusMutex,DetailMutex};};
struct Diagnostics {
  void noteCommand(uint8_t,uint8_t,uint8_t,uint8_t,bool,uint32_t) {}
  void record(int,uint32_t,uint32_t) {}
};
static Diagnostics diagnostics;
static Diagnostics& displayTransportDiagnostics() {return diagnostics;}
struct Bus {bool lastRxWasNetwork() const {return false;}};
struct Wifi {bool handleConfig(const Frame&) {return false;}};
enum {UI_DEFER_MASTER_LINK=1,FAULT_MASTER_TIMEOUT=1};
static bool ui_needs_defer() {return true;}
static void ui_defer_flags(int) {}
static bool lv_update_master_link_ui() {return false;}
static void lv_update_app_values() {}
static void bus_update_monitor_foreign_frame(const Frame&) {}
static void handle_discover(const Frame&) {}
static void rs485_discover(const Frame&) {}
static void schedule_discover_response(const Frame&) {}
static void handle_set_address_uid(const Frame&) {}
static void rs485_set_address_uid(const Frame&) {}
struct Worker {bool ioBusy() const {return false;}};
'''
    names = []
    for ino in sorted((ROOT / 'Module').glob('*/*.ino')):
        names.append(ino.stem)
        source = ino.read_text(encoding='utf-8-sig')
        handler = 'handle_rs485' if ino.stem in ('JbcBusModule', 'JbcUsbModule') else 'handle_frame'
        prologue = function(source, handler)
        marker = '\n  if (local_tx.busy()' if ino.stem in ('ModbusRtuModule', 'UniversalRs232Module') else (
            '\n  if (rs485_worker.ioBusy())' if ino.stem == 'JbcUsbModule' else '\n  if (ofe_handle_power_save_command')
        prologue = prologue[:prologue.index(marker)] + '\n}\n'
        fixture += '\nnamespace ' + ino.stem + ' {\n' + r'''
static uint8_t module_addr=0x30;
static std::atomic<uint32_t> last_master_ms{0};
static uint16_t fault_mask=0;
static OfeStatusLed ofe_status_leds;
static ofe_connection::Policy connection_monitor;
static int status_exchange,detail_exchange;
static Bus bus;
static Wifi display_wifi;
static Worker rs485_worker;
static void display_node_cli_handle(const Frame&) {}
static void node_cli_handle(const Frame&) {}
static void fan_cli_handle(const Frame&) {}
static uint8_t status_led_sync_brightness(uint8_t n) {return n;}
'''
        fixture += function(source, 'handle_led_sync') + '\n' + prologue
        fixture += 'static void receive(const Frame& f) {' + handler + '(f);}\n}\n'
    assert len(names) == 11
    fixture += r'''
template<class Receive> void check(Receive receive,std::atomic<uint32_t>& last,OfeStatusLed& led) {
  Frame sync;sync.src=ADDR_MASTER;sync.dst=ADDR_BROADCAST;sync.cmd=CMD_LED_SYNC;sync.len=6;
  sync.payload[0]=100;sync.payload[4]=1;sync.payload[5]=20;
  clock_ms=100;last=0;
  receive(sync);assert(last==0&&led.brightness()==20);
  Frame discover=sync;discover.cmd=CMD_DISCOVER_MODULES;
  receive(discover);assert(last==0);
  Frame cli=sync;cli.dst=0x30;cli.cmd=ofe_node_cli::Command;
  receive(cli);assert(last==0); // Diagnostic commands must not establish a control link.
  Frame locate=sync;locate.cmd=CMD_LOCATE_SYNC;locate.len=ofe_locate::SYNC_BYTES;
  uint8_t locate_map[ofe_locate::SYNC_BYTES];
  ofe_locate::initialize(locate_map);ofe_locate::set(locate_map,0x30);
  memcpy(locate.payload,locate_map,sizeof(locate_map));
  receive(locate);assert(last==0);
  Frame info=sync;info.dst=0x31;info.cmd=CMD_INFO;info.len=0;
  receive(info);assert(last==0); // Other module traffic is not our link.
  info.dst=0x30;info.src=0x20;receive(info);assert(last==0);
  info.src=ADDR_MASTER;receive(info);assert(last==100);
  led.setBusOnline(true);assert(led.moduleEvent()==OFE_LED_EVENT_LOCATE);
  clock_ms=500;receive(sync);assert(last==500);
  clock_ms=600;receive(locate);assert(last==500);
  receive(cli);assert(last==500); // Nor extend an established output failsafe.
  clock_ms=700;sync.src=0x20;sync.payload[5]=40;receive(sync);
  assert(last==500&&led.brightness()==20); // Foreign sync cannot change brightness.
  sync.src=ADDR_MASTER;sync.len=5;receive(sync);assert(last==500);
  sync.len=6;clock_ms=8500;receive(sync);assert(last==8500); // Inclusive timeout.
  clock_ms=16501;receive(sync);assert(last==8500); // A dead link cannot be revived by broadcast.
  clock_ms=17000;receive(discover);receive(locate);assert(last==8500);
  receive(info);assert(last==17000);
  clock_ms=18000;receive(sync);assert(last==18000);
  last=UINT32_MAX-100;clock_ms=99;receive(sync);assert(last==99);
  last=UINT32_MAX-100;clock_ms=8000;receive(sync);assert(last==UINT32_MAX-100);
}
int main() {
'''
    for name in names:
        fixture += f'  check({name}::receive,{name}::last_master_ms,{name}::ofe_status_leds);\n'
    fixture += '  std::puts("PASS: eleven real receive prologues, initial/offline broadcasts, direct/foreign traffic, sync/locate, timeout/reconnect and wrap");\n}\n'
    cpp = OUT / 'master_link.cpp'
    cpp.write_text(fixture, encoding='utf-8')
    vc = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk = Path('C:/Program Files (x86)/Windows Kits/10'); ver = '10.0.26100.0'
    env = dict(os.environ)
    env['INCLUDE'] = ';'.join(str(p) for p in (vc/'include', sdk/f'Include/{ver}/ucrt', sdk/f'Include/{ver}/shared', sdk/f'Include/{ver}/um'))
    env['LIB'] = ';'.join(str(p) for p in (vc/'lib/x64', sdk/f'Lib/{ver}/ucrt/x64', sdk/f'Lib/{ver}/um/x64'))
    exe = OUT / 'master_link.exe'
    subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'), '/nologo', '/EHsc', '/std:c++17', '/utf-8', '/W3', '/O2',
                    '/I'+str(SRC), '/I'+str(ROOT/'tools/tests/mcu_capacity_native/stubs'),
                    str(cpp), '/Fo'+str(OUT)+'/', '/Fe'+str(exe)], env=env, check=True)
    subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
