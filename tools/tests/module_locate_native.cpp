#include <cstdint>
#include <atomic>
#include <vector>
#include <cassert>
#include <cstdio>
static uint32_t clock_ms = 100;
uint32_t millis() { return clock_ms; }
#define private public
#include "OfeStatusLed.h"
#undef private
#include "OfeConnectionMonitor.h"
#include "ModuleAlarmPolicy.h"
using namespace jbc_rs485;
namespace jbc_rs485 {
void put_u32_le(uint8_t* p, uint32_t n) { for (unsigned i=0;i<4;++i) p[i]=uint8_t(n>>(8*i)); }
}
template<class T> T constrain(T v, T a, T b) { return v<a?a:v>b?b:v; }
struct SchedulerBusLock { bool locked=true; SchedulerBusLock(void*,int){} };
enum { TRACE_TX };
struct MasterScheduler {
  ModuleRegistry registry_;
  void* bus_mutex_ = nullptr;
  bool led_enabled_ = true, locate_sync_pending_ = true;
  uint8_t led_brightness_pct_ = 50, seq_ = 0;
  uint8_t active_output_addr_ = 0x20, preferred_output_addr_ = 0;
  uint32_t last_led_sync_ms_ = 0;
  struct { bool active=false; uint8_t target_addr=0; unsigned requests=0; } trace_stats_;
  struct { std::vector<Frame> frames; void send(const Frame& f) {frames.push_back(f);} } link_;
  template<class... T> void traceLog(T...) {}
  void busDiagRecordTx(const Frame&) {}
  void broadcastLedSync(uint32_t);
  bool setModuleLocate(uint64_t, bool);
  ofe_module_alarm::State moduleAlarmState(const ModuleRecord& r) const {
    return ofe_module_alarm::evaluate(r,active_output_addr_,preferred_output_addr_);
  }
} scheduler;
static const MasterScheduler& master_read_scheduler() { return scheduler; }
#include "scheduler.inc.h"
#include "web.inc.h"
#include "receivers.inc.h"

void check_receiver(void (*receive)(const Frame&), OfeStatusLed& led) {
  led.setBusOnline(true); led.setModuleEvent(OFE_LED_EVENT_DEVICE_ONLINE);
  Frame f; f.dst=ADDR_BROADCAST; f.cmd=CMD_LOCATE_SYNC; f.src=ADDR_MASTER;
  uint8_t payload[ofe_locate::SYNC_BYTES];ofe_locate::initialize(payload);ofe_locate::set(payload,0x30);
  f.len=sizeof(payload);memcpy(f.payload,payload,sizeof(payload));
  receive(f);assert(led.moduleEvent()==OFE_LED_EVENT_LOCATE);
  ofe_locate::initialize(payload);memcpy(f.payload,payload,sizeof(payload));
  f.src=0x20;receive(f);assert(led.moduleEvent()==OFE_LED_EVENT_LOCATE);
  f.src=ADDR_MASTER;f.len--;receive(f);assert(led.moduleEvent()==OFE_LED_EVENT_LOCATE);
  f.len++;receive(f);assert(led.moduleEvent()==OFE_LED_EVENT_DEVICE_ONLINE);
}

int main() {
  uint8_t payload[ofe_locate::SYNC_BYTES];
  for (uint8_t a=0x10;a<=0x6F;++a) {
    ofe_locate::initialize(payload);ofe_locate::set(payload,a);
    for (uint8_t b=0x10;b<=0x6F;++b) {
      ofe_locate::Lease lease;assert(lease.sync(payload,sizeof(payload),b,100));
      assert(lease.active(100)==(a==b));assert(!lease.active(8100));
    }
  }
  ofe_locate::Lease lease;ofe_locate::initialize(payload);ofe_locate::set(payload,0x30);
  assert(lease.sync(payload,sizeof(payload),0x30,UINT32_MAX-1000));
  assert(lease.active(6998)&&!lease.active(6999));
  assert(!lease.sync(nullptr,sizeof(payload),0x30,100));
  assert(!lease.sync(payload,0,0x30,100));
  assert(!lease.sync(payload,sizeof(payload),0x70,100));
  payload[1]=2;assert(!lease.sync(payload,sizeof(payload),0x30,100));payload[1]=1;

  OfeStatusLed led;led.setBusOnline(true);led.setModuleEvent(OFE_LED_EVENT_WARNING);
  led.syncLocate(payload,sizeof(payload),0x30,clock_ms);
  assert(led.moduleEvent()==OFE_LED_EVENT_LOCATE);
  const auto& style=OFE_LED_DEFAULT_STYLES[OFE_LED_EVENT_LOCATE];
  auto blue=led.render(style,0),white=led.render(style,300);
  assert(blue.b==255&&blue.w==0&&white.w==255&&white.b==0);
  led.setModuleEvent(OFE_LED_EVENT_CRITICAL);assert(led.moduleEvent()==OFE_LED_EVENT_CRITICAL);
  led.setFirmwareUpdate(true);assert(led.moduleEvent()==OFE_LED_EVENT_FW_UPDATE);
  led.setFirmwareUpdate(false);led.setModuleEvent(OFE_LED_EVENT_WARNING);
  led.setBusOnline(false);assert(led.moduleEvent()==OFE_LED_EVENT_WARNING);
  led.setBusOnline(true);clock_ms+=8000;assert(led.moduleEvent()==OFE_LED_EVENT_WARNING);clock_ms=100;
#include "receiver_calls.inc.h"

  scheduler.broadcastLedSync(clock_ms);
  assert(scheduler.link_.frames.size()==2&&scheduler.link_.frames.back().cmd==CMD_LOCATE_SYNC);
  scheduler.link_.frames.clear();scheduler.broadcastLedSync(clock_ms);
  assert(scheduler.link_.frames.size()==1); // No per-second locate traffic while idle.
  assert(scheduler.registry_.begin());
  auto* r=scheduler.registry_.upsert(0x30);assert(r);
  r->uid=123;r->online=true;r->caps=CAP_MODULE_LOCATE;r->type=MODULE_FAN_IO;
  assert(!scheduler.setModuleLocate(0,true)&&!scheduler.setModuleLocate(124,true));
  assert(scheduler.setModuleLocate(123,true)&&r->locate_active);
  assert(module_effective_led_event(*r)==OFE_LED_EVENT_LOCATE);
  scheduler.link_.frames.clear();scheduler.broadcastLedSync(clock_ms);
  assert(scheduler.link_.frames.size()==2);
  auto f=scheduler.link_.frames.back();ofe_locate::Lease received;
  received.sync(f.payload,f.len,0x30,clock_ms);assert(received.active(clock_ms));
  r->led_evt_event=OFE_LED_EVENT_CRITICAL;assert(module_effective_led_event(*r)==OFE_LED_EVENT_CRITICAL);
  r->led_evt_event=OFE_LED_EVENT_FW_UPDATE;assert(module_effective_led_event(*r)==OFE_LED_EVENT_FW_UPDATE);
  r->led_evt_event=OFE_LED_EVENT_DEVICE_ONLINE;
  r=scheduler.registry_.bindUidToAddress(123,0x31);assert(r&&r->locate_active);
  assert(scheduler.setModuleLocate(123,false)&&!r->locate_active);
  scheduler.link_.frames.clear();scheduler.broadcastLedSync(clock_ms);
  assert(scheduler.link_.frames.size()==2);
  f=scheduler.link_.frames.back();received.sync(f.payload,f.len,0x31,clock_ms);assert(!received.active(clock_ms));
  assert(scheduler.setModuleLocate(123,true));r->online=false;
  assert(!scheduler.setModuleLocate(123,true));
  scheduler.broadcastLedSync(clock_ms);assert(!r->locate_active);
  scheduler.link_.frames.clear();scheduler.broadcastLedSync(clock_ms);
  assert(scheduler.link_.frames.size()==1);
  r->online=true;r->caps=0;assert(!scheduler.setModuleLocate(123,true));
  std::puts("PASS: locate map isolation, invalid frames, wrap/lease expiry, LED priority/colors, eleven real receivers and idle bus traffic");
}
