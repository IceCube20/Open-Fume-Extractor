#include <cstdint>
static uint32_t clock_ms = 100;
uint32_t millis() { return clock_ms; }
#include "OfeConnectionLed.h"
#include "ModuleAlarmPolicy.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace jbc_rs485;
namespace jbc_rs485 { uint32_t get_u32_le(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; } }
struct Scheduler {
  uint8_t output = 0x20, preferred = 0;
  ofe_module_alarm::State moduleAlarmState(const ModuleRecord& rec) const { return ofe_module_alarm::evaluate(rec, output, preferred); }
} scheduler;
static const Scheduler& master_read_scheduler() { return scheduler; }
#include "module_web_led.inc.h"
#include "module_led_sync.inc.h"

int main() {
  uint8_t payload[ofe_connection::SYNC_BYTES]{};
  for (unsigned i = 0; i < 6; ++i) payload[i] = uint8_t(i + 10);
  ofe_connection::initialize(payload);
  for (unsigned i = 0; i < 6; ++i) assert(payload[i] == i + 10);
  for (unsigned a = 0x10; a <= 0x6F; ++a) ofe_connection::set(payload, uint8_t(a), a % 2, a % 3 == 0);
  for (unsigned a = 0x10; a <= 0x6F; ++a) {
    ofe_connection::Policy policy; policy.sync(payload, sizeof(payload), uint8_t(a), 100);
    assert(policy.required(100) == (a % 3 == 0));
    assert(policy.enabled(100) == (!(a % 2) || a % 3 == 0));
    assert(policy.enabled(8101) && !policy.required(8101));
    policy.sync(payload, 6, uint8_t(a), 200); assert(policy.enabled(200) && !policy.required(200));
    policy.sync(payload, sizeof(payload)-1, uint8_t(a), 200); assert(policy.enabled(200));
  }
  ofe_connection::initialize(payload); ofe_connection::set(payload, 0x30, true, false);
  ofe_connection::Policy policy; policy.sync(payload, sizeof(payload), 0x30, UINT32_MAX-1000);
  assert(!policy.enabled(6999) && policy.enabled(7000));
  payload[7] = 2; policy.sync(payload, sizeof(payload), 0x30, 100); assert(policy.enabled(100));
  payload[7] = 1; policy.sync(payload, sizeof(payload), 0xFF, 100); assert(policy.enabled(100));
  policy.sync(payload, sizeof(payload), 0x30, 100);
  assert(ofe_connection_event(policy,100,false,false,false,1,1,0x3801,0x800) == OFE_LED_EVENT_OFF);
  assert(ofe_connection_event(policy,100,false,false,false,0x801,1,0x3801,0x800) == OFE_LED_EVENT_OFF);
  assert(ofe_connection_event(policy,100,true,false,false,0x800,1,0x3801,0x800) == OFE_LED_EVENT_DEVICE_ONLINE);
  assert(ofe_connection_event(policy,100,false,false,false,0x1001,1,0x3801,0x800) == OFE_LED_EVENT_WARNING);
  assert(ofe_connection_event(policy,100,false,false,false,0x4001,1,0x3801,0x800) == OFE_LED_EVENT_CRITICAL);
  assert(ofe_connection_event(policy,100,false,false,false,3,1,3) == OFE_LED_EVENT_WARNING);
  assert(ofe_connection_event(policy,100,false,false,false,5,1,3) == OFE_LED_EVENT_CRITICAL);
  assert(ofe_connection_event(policy,100,false,false,true,0,0,2) == OFE_LED_EVENT_WORK_ACTIVE);
  assert(ofe_connection_event(policy,100,true,true,false,0,0,2) == OFE_LED_EVENT_EXTRACTOR_ON);
  ofe_connection::set(payload,0x30,true,true); policy.sync(payload,sizeof(payload),0x30,100);
  assert(ofe_connection_event(policy,100,false,false,false,0,0,2) == OFE_LED_EVENT_CRITICAL);
  assert(ofe_connection_event(policy,100,true,false,false,1,1,3) == OFE_LED_EVENT_CRITICAL);
  assert(ofe_connection_event(policy,100,true,false,false,2,1,3) == OFE_LED_EVENT_WARNING);
  ofe_connection::set(payload,0x30,true,false);
  Frame frame; frame.src=ADDR_MASTER; frame.len=sizeof(payload); memcpy(frame.payload,payload,sizeof(payload));
  JbcBusModule::handle_led_sync(frame); JbcUsbModule::handle_led_sync(frame); WellerZeroSmogModule::handle_led_sync(frame);
  UniversalRs232Module::handle_led_sync(frame); ModbusRtuModule::handle_led_sync(frame);
  assert(!JbcBusModule::connection_monitor.enabled(100) && !JbcUsbModule::connection_monitor.enabled(100));
  assert(!WellerZeroSmogModule::connection_monitor.enabled(100));
  assert(!UniversalRs232Module::connection_monitor.enabled(100) && !ModbusRtuModule::connection_monitor.enabled(100));
  frame.len=6; JbcBusModule::handle_led_sync(frame); assert(JbcBusModule::connection_monitor.enabled(100));
  frame.len=sizeof(payload); frame.src=0x50; JbcBusModule::handle_led_sync(frame); assert(JbcBusModule::connection_monitor.enabled(100));
  for (uint8_t type : {MODULE_JBC_BUS,MODULE_JBC_USB,MODULE_WELLER_ZERO_SMOG,MODULE_UNIVERSAL_RS232,MODULE_MODBUS_RTU}) {
    ModuleRecord module; module.addr=0x30; module.online=true; module.type=type;
    module.caps=type==MODULE_JBC_BUS?CAP_JBC_BUS:type==MODULE_JBC_USB?CAP_JBC_USB:type==MODULE_WELLER_ZERO_SMOG?CAP_WELLER_INTERFACE:0;
    module.weller_uart_age_sec=0xFFFF;
    if(type==MODULE_UNIVERSAL_RS232||type==MODULE_MODBUS_RTU) module.output_fault_mask=0x801;
    module.led_evt_event=OFE_LED_EVENT_WARNING;
    assert(module_effective_led_event(module)==OFE_LED_EVENT_WARNING);
    module.led_evt_event=OFE_LED_EVENT_CRITICAL;
    assert(module_effective_led_event(module)==OFE_LED_EVENT_CRITICAL);
    module.led_evt_event=OFE_LED_EVENT_WARNING;
    module.connection_warnings_muted=true;
    assert(module_effective_led_event(module)==OFE_LED_EVENT_OFF);
    assert(ofe_module_alarm::localDisconnected(module)); // Status survives muting.
    scheduler.output=module.addr; assert(module_effective_led_event(module)==OFE_LED_EVENT_CRITICAL);
    scheduler.output=0x20; scheduler.preferred=module.addr; assert(module_effective_led_event(module)==OFE_LED_EVENT_CRITICAL);
    scheduler.preferred=0;
    module.led_evt_event=OFE_LED_EVENT_FW_UPDATE; assert(module_effective_led_event(module)==OFE_LED_EVENT_FW_UPDATE);
    module.led_evt_event=OFE_LED_EVENT_CRITICAL; assert(module_effective_led_event(module)==OFE_LED_EVENT_CRITICAL);
    module.led_evt_event=OFE_LED_EVENT_WARNING;
    if(type==MODULE_JBC_BUS){module.jbc_stat_error=2;assert(module_effective_led_event(module)==OFE_LED_EVENT_WARNING);}
    if(type==MODULE_WELLER_ZERO_SMOG){module.io_fault_mask=2;assert(module_effective_led_event(module)==OFE_LED_EVENT_WARNING);}
    if(type==MODULE_UNIVERSAL_RS232||type==MODULE_MODBUS_RTU){module.io_fault_mask=0x1000;assert(module_effective_led_event(module)==OFE_LED_EVENT_WARNING);assert(module.output_fault_mask==0x801);}
  }
  std::puts("PASS: 96-address LED sync, expiry/legacy/revision/wrap, real five-module receivers, physical/MCU EVT muting, required-output safety, faults and raw disconnected status");
}
