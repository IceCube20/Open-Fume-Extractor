#include <cassert>
#include <cstdio>
#include <new>
#include "ModuleRegistry.h"
#include "ExtractorLogic.h"
#include "RequestWaitProbe.h"
#include "ModuleLabelPolicy.h"
using namespace jbc_rs485;
static unsigned lock_depth=0;
static bool lock_available=true;
static uint32_t clock_ms=12345;
static uint32_t millis(){return clock_ms;}
#define pdMS_TO_TICKS(v) (v)
struct SerialStub {template<class T>void print(T){}template<class T>void print(T,int){}template<class T>void println(T,int=10){}} Serial;
#define HEX 16
static constexpr uint32_t MODULE_STATUS_TIMEOUT_MS=120,MODULE_IO_TIMEOUT_MS=70;
static constexpr uint32_t OFFLINE_REPROBE_INTERVAL_MS=750;
static void sync_fanio_gpio_entities(ModuleRecord&,uint16_t){}
static struct {bool active(uint8_t)const{return false;}} master_display_wifi;
struct SchedulerBusLock {
  bool locked;
  SchedulerBusLock(void*,unsigned):locked(lock_available){if(locked){assert(!lock_depth);++lock_depth;}}
  ~SchedulerBusLock(){if(locked)--lock_depth;}
};
class MasterScheduler {
public:
#include "diag-struct.inc.h"
  ModuleRegistry registry_;
  BusModuleDiag storage_[96],*bus_module_diag_=storage_;
  void* bus_mutex_=nullptr;
  uint32_t last_power_save_apply_ms_=99;
  uint32_t last_offline_reprobe_ms_=99;
  uint32_t last_hotplug_discovery_ms_=0,hotplug_discovery_window_until_ms_=0,pending_hotplug_scan_ms_=0;
  bool pending_hotplug_scan_=false,pending_hotplug_full_scan_=false;
  uint8_t pending_hotplug_addr_=ADDR_INVALID;
  struct {bool lastRxWasNetwork()const{return false;}} link_;
  struct {bool observe(const Frame&){return true;}} uid_discovery_;
  void noticeDiscoveryResponse(const Frame& frame);
  uint8_t next_offline_probe_index_=0,scanned_addr=0;
  unsigned scans=0;
  void scanAddress(uint8_t addr){scanned_addr=addr;++scans;}
  void pollOfflineModules();
  uint16_t last_system_jbc_error_=0,last_system_jbc_filter_life_=0,last_system_jbc_filter_sat_=0;
  struct Extractor {unsigned dirty=0;void markOutputDirty(){++dirty;}void updateOutputState(const OutputModuleState&){}} extractor_;
  Frame info,status_reply;
  uint8_t active_output_addr_=ADDR_INVALID;
  uint32_t full_io_poll_total_=0,compact_io_poll_total_=0;
  bool reply=true;
  int16_t busDiagIndex(uint8_t addr)const{return bus_module_diag_&&addr>=0x10&&addr<=0x6f?addr-0x10:-1;}
  bool resetBusModuleDiag(uint8_t addr);
  void pruneScanModules();
  bool readInfo(uint8_t addr);
  void invalidateModuleAfterFirmwareUpdate(uint8_t addr);
  void confirmFirmwareRecoveryStatus(uint8_t addr);
  bool readOutputStatus(uint8_t addr);
  bool readIoStatus(uint8_t addr,bool include_aliases);
  void selectRoles(){}void updateJbcAggregate(){}void updateInputRouting(){}
  bool request(uint8_t addr,uint8_t cmd,const uint8_t*,uint8_t,Frame& out,uint32_t) {
    assert(!lock_depth&&(cmd==CMD_INFO||cmd==CMD_GET_STATUS||cmd==CMD_GET_IO));
    const int16_t index=busDiagIndex(addr);
    if(index>=0){++storage_[index].requests;if(reply)++storage_[index].responses;}
    out=cmd==CMD_INFO?info:status_reply;return reply;
  }
  BusModuleDiag& diag(uint8_t addr){return storage_[addr-0x10];}
  void setInfo(uint64_t uid) {
    info=Frame();info.dst=ADDR_MASTER;info.src=0x20;info.cmd=CMD_INFO|0x80;info.len=18;
    info.payload[0]=STATUS_OK;info.payload[1]=MODULE_FAN_IO_PRO;
    info.payload[2]=PROTOCOL_VERSION;put_u64_le(info.payload+8,uid);info.payload[17]=1;
  }
};
#include "diag-methods.inc.h"
// Registry and lifecycle code need only these endian helpers, not UART/ESP drivers.
namespace jbc_rs485 {
uint64_t get_u64_le(const uint8_t* b){uint64_t n=0;for(unsigned i=0;i<8;++i)n|=uint64_t(b[i])<<(8*i);return n;}
uint16_t get_u16_le(const uint8_t* b){return uint16_t(b[0])|(uint16_t(b[1])<<8);}
void put_u64_le(uint8_t* b,uint64_t n){for(unsigned i=0;i<8;++i)b[i]=uint8_t(n>>(8*i));}
}
int main() {
  MasterScheduler s;assert(s.registry_.begin());
  auto* old=s.registry_.bindUidToAddress(123,0x20);old->bus_diag_attached=true;
  old->timeout_count=4;old->online=false;old->seen_in_scan=false;
  auto* keep=s.registry_.bindUidToAddress(456,0x30);keep->seen_in_scan=true;keep->bus_diag_attached=true;
  s.diag(0x20).timeouts=7;s.diag(0x20).bad_seq=2;s.diag(0x20).last_timeout_ms=99;
  s.diag(0x20).last_timeout_probe_valid=true;s.diag(0x20).last_timeout_length_error.actual_length=99;
  s.diag(0x30).timeouts=11;
  // A normal INFO refresh/reconnect is not permission to forget historical errors.
  s.setInfo(123);assert(s.readInfo(0x20));
  assert(s.diag(0x20).timeouts==7&&s.registry_.find(0x20)->timeout_count==4);
  s.registry_.find(0x20)->seen_in_scan=false;
  {SchedulerBusLock lock(nullptr,0);s.pruneScanModules();}
  assert(!s.registry_.find(0x20)&&s.registry_.find(0x30)&&s.extractor_.dirty==1);
  assert(s.diag(0x20).timeouts==0&&s.diag(0x20).bad_seq==0&&!s.diag(0x20).last_timeout_probe_valid);
  assert(s.diag(0x20).last_timeout_length_error.actual_length==0);
  assert(s.diag(0x20).last_timeout_seq==0xff&&s.diag(0x20).last_maintenance_timeout_seq==0xff);
  assert(s.diag(0x30).timeouts==11);
  // INFO probing an empty address must not become the next device's history.
  s.diag(0x20).requests=42;s.diag(0x20).timeouts=13;s.diag(0x20).bad_cmd=9;
  // Auto-addressing can already have created the record before the first INFO.
  assert(s.registry_.bindUidToAddress(123,0x20));
  s.setInfo(123);assert(s.readInfo(0x20));
  assert(s.registry_.find(0x20)->bus_diag_attached&&s.registry_.find(0x20)->timeout_count==0);
  assert(!s.diag(0x20).timeouts&&!s.diag(0x20).requests&&!s.diag(0x20).bad_cmd);
  s.diag(0x20).timeouts=3;assert(s.readInfo(0x20));assert(s.diag(0x20).timeouts==3);
  // Wrong identity/status, an unavailable mutex or missing diagnostics do not
  // clear someone else's errors or dereference missing storage.
  s.setInfo(999);assert(!s.readInfo(0x20));assert(s.diag(0x20).timeouts==3);
  s.setInfo(123);s.info.cmd=CMD_GET_CAPS|0x80;assert(!s.readInfo(0x20));assert(s.diag(0x20).timeouts==3);
  s.setInfo(123);lock_available=false;assert(!s.readInfo(0x20));lock_available=true;
  {SchedulerBusLock lock(nullptr,0);assert(!s.resetBusModuleDiag(0));assert(!s.resetBusModuleDiag(0x70));}
  s.registry_.removeAddress(0x20);s.bus_module_diag_=nullptr;
  assert(s.readInfo(0x20)&&!s.registry_.find(0x20)->bus_diag_attached);
  s.bus_module_diag_=s.storage_;assert(s.readInfo(0x20));assert(!s.diag(0x20).timeouts);
  auto* restarting=s.registry_.find(0x20);restarting->firmware_recovery_pending=true;
  restarting->firmware_recovery_started_ms=clock_ms;
  assert(s.readInfo(0x20)&&restarting->firmware_recovery_pending&&restarting->firmware_recovery_info_received);
  s.confirmFirmwareRecoveryStatus(0x20);assert(restarting->firmware_recovery_pending);
  clock_ms+=999;s.confirmFirmwareRecoveryStatus(0x20);assert(restarting->firmware_recovery_pending);
  clock_ms++;assert(s.readInfo(0x20)&&restarting->firmware_recovery_pending);
  s.confirmFirmwareRecoveryStatus(0x20);
  assert(!restarting->firmware_recovery_pending&&!restarting->firmware_recovery_info_received);
  restarting->timeout_count=4;restarting->miss_count=7;restarting->consecutive_timeouts=2;
  s.diag(0x20).timeouts=3;s.invalidateModuleAfterFirmwareUpdate(0x20);
  assert(restarting->firmware_recovery_pending&&!restarting->firmware_recovery_info_received&&!restarting->online&&restarting->consecutive_timeouts==0);
  assert(restarting->timeout_count==4&&restarting->miss_count==7&&s.diag(0x20).timeouts==3);
  // A status before identity, or an invalid identity, cannot release recovery.
  clock_ms+=1000;s.confirmFirmwareRecoveryStatus(0x20);assert(restarting->firmware_recovery_pending);
  s.setInfo(999);assert(!s.readInfo(0x20));assert(!restarting->firmware_recovery_info_received);
  s.setInfo(123);s.info.payload[0]=STATUS_BAD_VALUE;
  assert(!s.readInfo(0x20)&&!restarting->firmware_recovery_info_received);
  s.setInfo(123);s.info.len=5;
  assert(!s.readInfo(0x20)&&!restarting->firmware_recovery_info_received);
  s.setInfo(123);assert(s.readInfo(0x20)&&restarting->firmware_recovery_pending);
  auto* peer=s.registry_.find(0x30);peer->firmware_recovery_pending=true;
  peer->firmware_recovery_info_received=true;peer->firmware_recovery_started_ms=clock_ms-1000;
  s.confirmFirmwareRecoveryStatus(0x20);
  assert(!restarting->firmware_recovery_pending&&peer->firmware_recovery_pending);
  // A new OTA clears the previous identity handshake, including across wrap.
  restarting->firmware_recovery_info_received=true;
  clock_ms=0xffffff00U;s.invalidateModuleAfterFirmwareUpdate(0x20);
  assert(!restarting->firmware_recovery_info_received);
  s.setInfo(123);assert(s.readInfo(0x20));
  clock_ms+=1000;s.confirmFirmwareRecoveryStatus(0x20);assert(!restarting->firmware_recovery_pending);
  s.confirmFirmwareRecoveryStatus(0x70); // unknown address is harmless
  // Exercise actual status decoders, not only a simulated success callback.
  s.invalidateModuleAfterFirmwareUpdate(0x20);clock_ms+=1000;
  s.status_reply=Frame();s.status_reply.cmd=CMD_GET_IO|0x80;
  s.status_reply.len=7;s.status_reply.payload[0]=STATUS_OK;
  assert(s.readIoStatus(0x20,false)&&restarting->firmware_recovery_pending); // no INFO yet
  s.setInfo(123);assert(s.readInfo(0x20));
  s.reply=false;assert(!s.readOutputStatus(0x20));s.reply=true;
  assert(restarting->firmware_recovery_pending);
  s.status_reply.cmd=CMD_GET_STATUS|0x80;s.status_reply.len=7;
  assert(!s.readOutputStatus(0x20)&&restarting->firmware_recovery_pending);
  s.status_reply.len=8;s.status_reply.payload[0]=STATUS_BAD_VALUE;
  assert(!s.readOutputStatus(0x20)&&restarting->firmware_recovery_pending);
  s.status_reply.payload[0]=STATUS_OK;s.status_reply.cmd=CMD_GET_CAPS|0x80;
  assert(!s.readOutputStatus(0x20)&&restarting->firmware_recovery_pending);
  s.status_reply.cmd=CMD_GET_STATUS|0x80;s.status_reply.payload[6]=1;
  assert(s.readOutputStatus(0x20)&&!restarting->firmware_recovery_pending);
  assert(restarting->output_fault_mask==1); // a local device fault is still valid OFE status
  s.invalidateModuleAfterFirmwareUpdate(0x20);clock_ms+=1000;
  s.setInfo(123);assert(s.readInfo(0x20));
  s.status_reply=Frame();s.status_reply.cmd=CMD_GET_IO|0x80;
  s.status_reply.len=6;s.status_reply.payload[0]=STATUS_OK;
  assert(!s.readIoStatus(0x20,false)&&restarting->firmware_recovery_pending);
  s.status_reply.len=7;s.status_reply.payload[0]=STATUS_BAD_VALUE;
  assert(!s.readIoStatus(0x20,false)&&restarting->firmware_recovery_pending);
  s.status_reply.payload[0]=STATUS_OK;
  assert(s.readIoStatus(0x20,false)&&!restarting->firmware_recovery_pending);
  // Prefer the known OTA target, without a broadcast or extra per-tick probes.
  peer->firmware_recovery_pending=false;peer->online=false;
  s.invalidateModuleAfterFirmwareUpdate(0x20);
  s.next_offline_probe_index_=0;
  clock_ms+=750;s.pollOfflineModules();
  assert(s.scans==1&&s.scanned_addr==0x30); // target still within its 1s settling guard
  clock_ms+=750;s.pollOfflineModules();
  assert(s.scans==2&&s.scanned_addr==0x20); // pending OTA takes priority over round-robin
  s.pollOfflineModules();assert(s.scans==2); // same poll budget, not a spin/retry loop
  restarting->online=true;
  clock_ms+=750;s.pollOfflineModules();assert(s.scans==3&&s.scanned_addr==0x30);
  // Settling/deadline arithmetic also works across millis wrap.
  clock_ms=0xffffff00U;s.invalidateModuleAfterFirmwareUpdate(0x20);
  clock_ms+=1500;s.last_offline_reprobe_ms_=clock_ms-750;
  s.pollOfflineModules();assert(s.scans==4&&s.scanned_addr==0x20);
  // A known offline/restarting UID uses directed refresh even at its type's
  // default address; a conflicting identity still requires full assignment.
  Frame joined;joined.src=0x20;joined.dst=ADDR_MASTER;joined.cmd=CMD_DISCOVER_UID|0x80;
  joined.len=18;joined.payload[0]=STATUS_OK;joined.payload[1]=MODULE_FAN_IO_PRO;
  put_u64_le(joined.payload+2,123);joined.payload[10]=0x20;
  s.hotplug_discovery_window_until_ms_=clock_ms+64;
  s.noticeDiscoveryResponse(joined);
  assert(s.pending_hotplug_scan_&&!s.pending_hotplug_full_scan_&&s.pending_hotplug_addr_==0x20);
  s.pending_hotplug_scan_=false;
  clock_ms+=64;s.noticeDiscoveryResponse(joined);assert(!s.pending_hotplug_scan_);
  s.hotplug_discovery_window_until_ms_=clock_ms+64;
  put_u64_le(joined.payload+2,999);s.noticeDiscoveryResponse(joined);
  assert(s.pending_hotplug_scan_&&s.pending_hotplug_full_scan_&&s.pending_hotplug_addr_==ADDR_INVALID);
  std::puts("PASS: actual registry + INFO/prune/reset lifecycle: delete/recreate, prebound UID, empty-address history, retained reconnect/other module, sentinel defaults, bad replies, lock failure and absent diagnostics");
}
