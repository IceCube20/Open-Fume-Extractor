#include "Rs485PeripheralBus.h"
#include "WifiSendDiagnostics.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace jbc_rs485;

static uint32_t now_ms=1000;
extern "C" int64_t esp_timer_get_time() { return int64_t(now_ms)*1000; }
static uint32_t millis() { return now_ms; }
static bool bus_available=true;
struct SchedulerBusLock {
  bool locked;
  SchedulerBusLock(void*, unsigned) : locked(bus_available) {}
};
struct ModuleRecord {
  bool display_async_pending=false;
  uint8_t display_async_seq=0xff,display_async_cmd=0;
  uint32_t display_async_started_ms=0,display_async_timeout_ms=0;
};
struct WifiStub {
  bool online=true;
  bool active(uint8_t addr) const { return online&&addr==0x41; }
} master_display_wifi;
struct SerialStub : Stream {
  size_t written=0;
  size_t write(uint8_t) override { ++written; return 1; }
  int available() override { return 0; }
  int read() override { return -1; }
  void flush() override {}
};
struct RouteStub {
  unsigned attempts=0;
  bool enqueue=false;
  Frame last;
  static bool send(void* context,const Frame& frame) {
    auto& self=*static_cast<RouteStub*>(context);
    ++self.attempts;self.last=frame;return self.enqueue;
  }
};
class MasterScheduler {
 public:
  struct {
    ModuleRecord display;
    ModuleRecord* find(uint8_t addr) { return addr==0x41 ? &display : nullptr; }
  } registry_;
  struct { uint32_t requests=0,recovery_requests=0; } bus_module_diag_[1];
  struct { uint32_t requests=0; } trace_stats_;
  enum class RequestDiagnosticsKind { Normal, Recovery };
  enum { TRACE_TX,TRACE_INFO };
  Link& link_;
  void* bus_mutex_=nullptr;
  bool module_fw_active_=false;
  uint8_t module_fw_target_=0,seq_=0;
  uint32_t request_total_=0,request_tx_payload_bytes_=0,tx_events=0,send_failures=0;
  explicit MasterScheduler(Link& link) : link_(link) {}
  int16_t busDiagIndex(uint8_t addr) { return addr==0x41 ? 0 : -1; }
  void busDiagRecordTx(const Frame&) { assert(link_.lastTxWasNetwork());++tx_events; }
  RequestDiagnosticsKind requestDiagnosticsKind(uint8_t,uint8_t) { return RequestDiagnosticsKind::Normal; }
  bool traceMatches(uint8_t) { return true; }
  void traceLog(uint8_t,int direction,uint8_t,uint8_t,const uint8_t*,uint8_t,uint16_t,const char*,uint8_t) {
    if(direction==TRACE_INFO)++send_failures;
  }
  bool startAsyncDisplayRequest(uint8_t,uint8_t,const uint8_t*,uint8_t,uint32_t);
};
#include "wifi_send_scheduler.inc.h"

int main() {
  SerialStub serial;Link link(serial);RouteStub route;
  link.setTransportHooks(&route,RouteStub::send,nullptr,nullptr);
  Frame frame;frame.dst=0x41;frame.src=ADDR_MASTER;frame.cmd=CMD_DISPLAY_MODULE_DETAIL;
  // Reproduce the old route: enqueue failure produces a physical command.
  link.send(frame);assert(serial.written>0&&!link.lastTxWasNetwork());
  const auto physical_bytes=serial.written;
  MasterScheduler master(link);
  const uint8_t payload[]={1,2,3,4};
  for(unsigned i=0;i<600;++i) {
    assert(!master.startAsyncDisplayRequest(0x41,frame.cmd,payload,sizeof(payload),1000));
    assert(!master.registry_.display.display_async_pending);
    assert(serial.written==physical_bytes);
    assert(master.request_total_==0&&master.tx_events==0&&master.trace_stats_.requests==0);
  }
  assert(master.send_failures==600);
  route.enqueue=true;
  assert(master.startAsyncDisplayRequest(0x41,frame.cmd,payload,sizeof(payload),1000));
  auto& rec=master.registry_.display;
  assert(rec.display_async_pending&&rec.display_async_started_ms==1000&&rec.display_async_timeout_ms==1000);
  assert(route.last.seq==rec.display_async_seq&&route.last.cmd==rec.display_async_cmd);
  assert(route.last.len==sizeof(payload)&&!memcmp(route.last.payload,payload,sizeof(payload)));
  assert(master.request_total_==1&&master.tx_events==1&&master.bus_module_diag_[0].requests==1);
  assert(master.request_tx_payload_bytes_==4&&serial.written==physical_bytes);
  const auto attempts=route.attempts;
  assert(!master.startAsyncDisplayRequest(0x41,frame.cmd,nullptr,0,1000));
  rec.display_async_pending=false;bus_available=false;
  assert(!master.startAsyncDisplayRequest(0x41,frame.cmd,nullptr,0,1000));
  bus_available=true;master.module_fw_active_=true;master.module_fw_target_=0x41;
  assert(!master.startAsyncDisplayRequest(0x41,frame.cmd,nullptr,0,1000));
  master.module_fw_active_=false;master_display_wifi.online=false;
  assert(!master.startAsyncDisplayRequest(0x41,frame.cmd,nullptr,0,1000));
  master_display_wifi.online=true;
  assert(!master.startAsyncDisplayRequest(0x41,frame.cmd,nullptr,MAX_PAYLOAD+1,1000));
  assert(route.attempts==attempts);
  master.seq_=255;
  assert(master.startAsyncDisplayRequest(0x41,CMD_GET_TELEMETRY,nullptr,0,1));
  assert(rec.display_async_seq==255&&rec.display_async_timeout_ms==120&&master.seq_==0);
  rec.display_async_pending=false;
  assert(master.startAsyncDisplayRequest(0x41,CMD_GET_TELEMETRY,nullptr,0,9999));
  assert(rec.display_async_seq==0&&rec.display_async_timeout_ms==1200);
  assert(serial.written==physical_bytes);
  // Existing general/cable requests retain their explicit serial fallback.
  route.enqueue=false;link.send(frame);assert(serial.written>physical_bytes);
  ofe_wifi::SendFailures diag;
  static_assert(sizeof(diag)<=16,"Fixed, bounded diagnostics per display");
  diag.count=UINT32_MAX;diag.note(UINT32_MAX,12,4,0x53,0x25);
  assert(diag.count==UINT32_MAX&&diag.error==12&&diag.sequence==0x25);
  diag.note(5,11,4,0x50,7);assert(diag.last_ms==5&&diag.command==0x50);
  puts("PASS: actual async scheduler + Link; 600 enqueue failures, no UART leak/pending timeout, recovery, payload, sequence wrap, busy/offline/OTA guards and bounded send diagnostics");
}
