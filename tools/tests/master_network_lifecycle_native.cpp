#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "MasterLanWifiPolicy.h"

enum wifi_mode_t { WIFI_OFF=0, WIFI_STA=1, WIFI_AP=2, WIFI_AP_STA=3 };
constexpr int WL_CONNECTED=3, WIFI_SCAN_RUNNING=-1;
static uint32_t now_ms=0, wifi_generation[2]={};
static bool ethernet=false, mdns_service_started=false, captive_active=false;
static bool wifi_sta_pending=false, wifi_sta_was_connected=false, ota=false, ble=false, c6_busy=false;
static bool c6_owned=false;
static uint32_t wifi_sta_start_ms=0, wifi_next_retry_ms=0, mqtt_next_connect_ms=0;
static std::atomic<bool> mqtt_network_reconnect_requested{false};
static char wifi_ssid[32]="test", wifi_password[32]="not-a-secret", master_hostname[32]="ofe-test";
static char master_ap_password[32]="test-password", master_ap_ssid[32]="ofe-setup";
static bool wifi_static_enabled=false;
static int wifi_static_ip=0,wifi_static_gateway=0,wifi_static_subnet=0,wifi_static_dns1=0,wifi_static_dns2=0;
static MasterLanWifiPolicy master_lan_wifi_policy;
static uint32_t millis() { return now_ms; }
struct Text { const char* c_str() const { return "192.0.2.1"; } };
struct Address { Text toString() const { return {}; } };
struct Wifi {
  wifi_mode_t current=WIFI_OFF;
  int connected=0,scan=-2;
  bool mode_ok=true;
  unsigned mode_calls=0;
  wifi_mode_t getMode() const { return current; }
  int status() const { return connected; }
  int scanComplete() const { return scan; }
  bool mode(wifi_mode_t next);
  void setSleep(bool) {}
  void setAutoReconnect(bool) {}
  bool config(int,int,int,int,int) { return true; }
  void begin(const char*,const char*) { connected=0; }
  bool softAP(const char*,const char*) { assert(current&WIFI_AP);return true; }
  bool softAPdisconnect(bool) { return mode(wifi_mode_t(current&~WIFI_AP)); }
  bool disconnect(bool,bool) { connected=0;return true; }
  Address softAPIP() const { return {}; }
  Address localIP() const { return {}; }
} WiFi;
struct Mdns {
  bool active=false,fail_begin=false;
  unsigned starts=0,stops=0,mask=0,generation[2]={};
  void validate() const {
    if (!active) return;
    // Model the stale esp-netif pointer seen in the real join_group panic.
    for(unsigned i=0;i<2;++i)if(mask&(1U<<i)) {
      assert(WiFi.current&(1U<<i));
      assert(generation[i]==wifi_generation[i]);
    }
  }
  bool begin(const char*) {
    assert(!active); ++starts;active=true;mask=WiFi.current;
    for(unsigned i=0;i<2;++i)generation[i]=wifi_generation[i];
    return !fail_begin;
  }
  void end() { validate();++stops;active=false; }
  template<class... T> void addService(T...) {}
  template<class... T> void addServiceTxt(T...) {}
} MDNS;
bool Wifi::mode(wifi_mode_t next) {
  ++mode_calls;
  if (!mode_ok) return false;
  const unsigned removed=current&~next;
  if(removed)assert(!MDNS.active); // Stop must precede netif destruction.
  for(unsigned i=0;i<2;++i)if((unsigned(current)^unsigned(next))&(1U<<i))++wifi_generation[i];
  current=next;
  if(!(current&WIFI_STA))connected=0;
  return true;
}
struct {
  template<class... T> void print(T...) {}
  template<class... T> void println(T...) {}
  template<class... T> void printf(T...) {}
} Serial;
struct { template<class... T> void start(T...) {} void stop() {} } dns;
struct { bool active() const { return ble; } } master_display_ble;
static bool master_update_active=false;
struct { bool firmwareUpdateActive() const { return ota; } } scheduler;
struct { void tick(uint32_t) {} } activity;
static auto& master_ethernet_activity() { return activity; }
struct C6 { void tick(uint32_t,bool) {} void pollVersion(uint32_t,bool) {} } c6;
static C6& hosted_c6() { return c6; }
static bool hosted_c6_radio_owned() { return c6_owned; }
static bool hosted_c6_busy() { return c6_busy; }
namespace ofe_audio { void clipServiceTick() {} }
static bool master_ethernet_ready() { return ethernet; }
static bool master_network_ready() { return ethernet || WiFi.status()==WL_CONNECTED; }
static Address master_network_ip() { return {}; }
static const char* master_network_transport() { return ethernet ? "Ethernet" : "WiFi"; }
static bool master_network_changed() {
  static unsigned previous=0;
  unsigned next=ethernet ? 2 : WiFi.status()==WL_CONNECTED ? 1 : 0;
  const bool changed=next!=previous;previous=next;return changed;
}
static void master_time_service_tick(uint32_t) {}
static void generate_setup_password(char* out,size_t size) { std::snprintf(out,size,"test-password"); }
static void apply_ap_hostname() {}
static void apply_sta_hostname() {}
static const char* uid_hex(uint64_t) { return "0000000000000001"; }
static uint64_t master_factory_uid() { return 1; }
#define OFE_WEB_MDNS_SERVICE "http"
#define OFE_WEB_PUBLIC_PORT 80
#define OFE_WEB_ORIGIN_PREFIX "http://"
#include "network_lifecycle_actual.h"

int main() {
  assert(wifi_change_mode(WIFI_STA));WiFi.connected=WL_CONNECTED;
  start_mdns_service();const auto starts=MDNS.starts,stops=MDNS.stops;
  for(unsigned i=0;i<1000;++i)start_mdns_service();
  assert(MDNS.starts==starts && MDNS.stops==stops);
  const auto changes=WiFi.mode_calls;
  assert(wifi_change_mode(WIFI_STA));assert(WiFi.mode_calls==changes);
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  for(unsigned i=0;i<1000;++i) {
    ethernet=true;now_ms+=10;wifi_service_tick();now_ms+=1500;wifi_service_tick();
    assert(WiFi.current==WIFI_OFF && master_lan_wifi_policy.suspended() && MDNS.active);
    MDNS.validate(); // ETH traffic after WiFi was removed must also be safe.
    ethernet=false;++now_ms;wifi_service_tick();
    assert(WiFi.current==WIFI_STA && wifi_sta_pending && !MDNS.active);
    MDNS.validate();WiFi.connected=WL_CONNECTED;++now_ms;wifi_service_tick();
    assert(!wifi_sta_pending && MDNS.active);MDNS.validate();
  }
  ethernet=true;++now_ms;wifi_service_tick();
  for(bool* busy:{&ota,&ble,&c6_busy}) {
    *busy=true;now_ms+=2000;wifi_service_tick();assert(WiFi.current==WIFI_STA);*busy=false;
  }
  now_ms+=1500;wifi_service_tick();assert(WiFi.current==WIFI_OFF);
  assert(wifi_change_mode(WIFI_STA)); // WiFi scan over Ethernet.
  master_lan_wifi_policy.requestScan(now_ms);WiFi.scan=WIFI_SCAN_RUNNING;
  now_ms+=2000;wifi_service_tick();assert(WiFi.current==WIFI_STA);MDNS.validate();
  WiFi.scan=-2;master_lan_wifi_policy.releaseScan();
#endif
  ethernet=false;wifi_ssid[0]=0;wifi_start_setup_ap();
  assert(WiFi.current==WIFI_AP && MDNS.active && captive_active);
  std::snprintf(wifi_ssid,sizeof(wifi_ssid),"test");wifi_start_sta_connect();
  assert(WiFi.current==WIFI_AP_STA && MDNS.active);
  WiFi.connected=WL_CONNECTED;wifi_on_sta_connected();
  assert(WiFi.current==WIFI_STA && !captive_active && MDNS.active);MDNS.validate();
  ethernet=true;WiFi.mode_ok=false;
  assert(!wifi_change_mode(WIFI_OFF));assert(MDNS.active);MDNS.validate();
  WiFi.mode_ok=true;
  stop_mdns_service();MDNS.fail_begin=true;start_mdns_service();
  assert(!mdns_service_started && !MDNS.active);
  MDNS.fail_begin=false;start_mdns_service();assert(mdns_service_started);MDNS.validate();
  std::puts("PASS: actual MCU mDNS/WiFi lifecycle; stop before netif deletion, idempotent start, AP/STA, failures and 1000 P4 LAN fallback cycles");
}
