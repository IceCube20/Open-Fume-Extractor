#include "ModuleAlarmPolicy.h"
#include "AutomationInputSignals.h"
#include "OfeDisplayAlarmPages.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>
using namespace jbc_rs485;
#include "wire.inc"
#include "alarm_codes.inc"
static std::vector<uint8_t> captured;
static bool wifi = false;
struct WifiStub { bool active(uint8_t) const { return wifi; } } master_display_wifi;
class MasterScheduler {
public:
  static constexpr uint8_t DISPLAY_ALARM_MAX_ITEMS = 6;
#include "alarm_types.inc"
  ModuleRegistry registry_;
  uint8_t active_output_addr_ = 0x20, preferred_output_addr_ = 0;
  bool mainInputSourceAvailable() const { return true; }
  uint16_t systemJbcError() const { return 0; }
  ofe_module_alarm::State moduleAlarmState(const ModuleRecord& rec) const {
    return ofe_module_alarm::evaluate(rec, active_output_addr_, preferred_output_addr_);
  }
  void buildDisplayAlarmSnapshot(bool, DisplayAlarmSnapshot&, uint8_t start = 0) const;
  bool sendDisplayAlarms(uint8_t, const DisplayAlarmSnapshot&);
  void completeDisplayCacheResponse(ModuleRecord&, uint8_t);
  bool startAsyncDisplayRequest(uint8_t, uint8_t, const uint8_t* data, uint8_t size, uint32_t) {
    captured.assign(data, data + size); return true;
  }
  bool request(uint8_t, uint8_t cmd, const uint8_t* data, uint8_t size, Frame& resp, uint16_t) {
    captured.assign(data, data + size); resp.cmd = cmd | 0x80; resp.len = 1; resp.payload[0] = STATUS_OK; return true;
  }
};
static constexpr uint32_t DISPLAY_WIFI_ASYNC_TIMEOUT_MS = 450;
static uint32_t millis() { return 1000; }
#include "alarm_snapshot.inc"
#include "sender.inc"

class String : public std::string {
public:
  using std::string::string;
  String(const std::string& value) : std::string(value) {}
  String(unsigned value) : std::string(std::to_string(value)) {}
};
struct lv_obj_t { int y=0, height=0, scroll=0; bool hidden=false; uint32_t bg=0, border=0; String text; };
struct lv_event_t {};
static lv_obj_t list, spacer, rows[8], titles[8], details[8];
static lv_obj_t* ui_alarm_list=&list;
static lv_obj_t* ui_alarm_spacer=&spacer;
static lv_obj_t* ui_alarm_rows[8];
static lv_obj_t* ui_alarm_titles[8];
static lv_obj_t* ui_alarm_details[8];
static bool online=true, light=false, german=false;
static uint8_t active_alarm_count=0, response=0xFF;
static constexpr unsigned UI_DEFER_APP_VALUES=1, LV_ANIM_OFF=0;
static void lv_alarm_scroll_event(lv_event_t*);
static const char* tr(const char* en,const char* de) { return german ? de : en; }
static bool master_link_online() { return online; }
static uint32_t lv_color_hex(uint32_t color) { return color; }
static uint32_t ui_theme_color(uint32_t dark,uint32_t bright) { return light ? bright : dark; }
static void lv_obj_set_height(lv_obj_t* obj,int value) { obj->height=value; }
static int lv_obj_get_height(lv_obj_t* obj) { return obj->height; }
static int lv_obj_get_scroll_y(lv_obj_t* obj) { return obj->scroll; }
static void lv_obj_scroll_to_y(lv_obj_t* obj,int value,unsigned) { obj->scroll=value; lv_alarm_scroll_event(nullptr); }
static void lv_obj_set_y(lv_obj_t* obj,int value) { obj->y=value; }
static void lv_set_text(lv_obj_t* obj,const String& value) { obj->text=value; }
static void lv_set_visible(lv_obj_t* obj,bool value) { obj->hidden=!value; }
static void lv_obj_set_style_bg_color(lv_obj_t* obj,uint32_t color,unsigned) { obj->bg=color; }
static void lv_obj_set_style_border_color(lv_obj_t* obj,uint32_t color,unsigned) { obj->border=color; }
static void lv_obj_set_style_shadow_color(lv_obj_t*,uint32_t,unsigned) {}
static void lv_set_bg_color_if_changed(lv_obj_t* obj,uint32_t color,unsigned n) { lv_obj_set_style_bg_color(obj,color,n); }
static void lv_set_border_color_if_changed(lv_obj_t* obj,uint32_t color,unsigned n) { lv_obj_set_style_border_color(obj,color,n); }
static String master_alarm_title_text(uint8_t addr,uint8_t,uint8_t) { return String(unsigned(addr)); }
static String master_alarm_detail_text(uint8_t,uint16_t value,uint8_t) { return String(unsigned(value)); }
static void lv_update_alarm_header_ui() {}
static bool ui_needs_defer() { return true; }
static void ui_defer_flags(unsigned) {}
static void lv_update_app_values() {}
static void send_status_response(const Frame&,uint8_t code) { response=code; }
struct DisplayStatusStub {
  bool master_alarm_valid=false;
  uint8_t master_alarm_count=0,master_alarm_item_count=0,master_alarm_critical_mask=0,master_alarm_critical=0;
  uint8_t master_alarm_addr[6]={},master_alarm_type[6]={},master_alarm_code[6]={};
  uint16_t master_alarm_value[6]={};
  char master_alarm_title[40]={},master_alarm_detail[72]={};
  char master_alarm_titles[3][40]={},master_alarm_details[3][72]={};
  ofe_display_alarms::Cache master_alarm_pages;
} status;
#include "receiver.inc"
#include "OfeDisplayAlarmListUi.inc.h"

static void deliver(const std::vector<uint8_t>& data) {
  Frame frame; assert(data.size() <= MAX_PAYLOAD); frame.len=uint8_t(data.size());
  std::copy(data.begin(),data.end(),frame.payload); response=0xFF; handle_display_alarms(frame);
}
static void verify_scroll(unsigned total) {
  for (int height : {220,378}) for (bool bright : {false,true}) for (bool de : {false,true}) {
    list.height=height; light=bright; german=de;
    for (unsigned index=0;index<total;++index) {
      list.scroll=int(index)*58; lv_alarm_scroll_event(nullptr);
      assert(active_alarm_count==total && spacer.height==int(total)*58-6);
      assert(list.scroll<=std::max(0,spacer.height-height));
      const unsigned first=unsigned(list.scroll/58);
      for (unsigned i=0;i<8;++i) {
        assert(rows[i].hidden==(first+i>=total));
        if (!rows[i].hidden) {
          const auto& item=status.master_alarm_pages.items[first+i];
          assert(rows[i].y==int(first+i)*58);
          assert(titles[i].text==String(unsigned(item.addr)));
          assert(details[i].text==String(unsigned(item.value)));
          assert(rows[i].border==((item.flags&1) ? 0xFF4D5E : 0xFFB020));
        }
      }
    }
  }
}
int main() {
  static_assert(std::is_trivially_copyable<ofe_display_alarms::Cache>::value,"Snapshot owned cache");
  static_assert(sizeof(ofe_display_alarms::Cache)<640,"Bounded RAM, no heap");
  for(unsigned i=0;i<8;++i) {ui_alarm_rows[i]=&rows[i];ui_alarm_titles[i]=&titles[i];ui_alarm_details[i]=&details[i];}
  MasterScheduler m; assert(m.registry_.begin());
  for(uint8_t i=0;i<ModuleRegistry::MAX_MODULES;++i) {
    auto* rec=m.registry_.upsert(0x20+i); assert(rec);
    rec->online=true;rec->role_output=true;rec->type=MODULE_FAN_IO;rec->io_fault_mask=6;
  }
  auto& receiver=*m.registry_.find(0x20);
  MasterScheduler::DisplayAlarmSnapshot snapshot;
  const unsigned total=2*ModuleRegistry::MAX_MODULES;
  std::vector<std::vector<uint8_t>> packets;
  for(uint8_t start=0;start<total;) {
    m.buildDisplayAlarmSnapshot(false,snapshot,start);
    receiver.display_alarm_page_start=start;
    wifi=false;assert(m.sendDisplayAlarms(0x20,snapshot));auto wired=captured;
    wifi=true;assert(m.sendDisplayAlarms(0x20,snapshot));assert(wired==captured && captured.size()<=85);
    assert(captured[0]==1 && captured[2]==6); // Unchanged legacy v1 prefix.
    receiver.display_cache_pending_mask=1;
    assert(receiver.display_alarm_page_start==start); // Sending alone never advances the cursor.
    if(!packets.empty()) assert(std::equal(captured.begin(),captured.begin()+40,packets[0].begin()));
    m.completeDisplayCacheResponse(receiver,CMD_DISPLAY_ALARMS);
    const unsigned next=unsigned(start)+snapshot.page_count;
    assert(receiver.display_alarm_page_start==(next<total ? next : 0));
    assert(bool(receiver.display_cache_pending_mask&1)==bool(next<total));
    packets.push_back(captured);start=uint8_t(next);
  }
  deliver(packets[0]);assert(response==STATUS_OK);lv_update_alarm_center();
  assert(status.master_alarm_pages.available==6 && active_alarm_count==total);
  assert(screensaver_alarm_count()==total && screensaver_alarm_is_critical());
  assert(screensaver_alarm_detail(screensaver_alarm_count()).find("+"+std::to_string(total-1))!=std::string::npos);
  // Missing first/middle pages, reordered pages and retransmissions do not mix generations.
  status=DisplayStatusStub();
  for(auto it=packets.rbegin();it!=packets.rend();++it) {deliver(*it);assert(response==STATUS_OK);deliver(*it);assert(response==STATUS_OK);}
  assert(status.master_alarm_pages.available==total);
  assert(screensaver_alarm_count()==total);
  // The MCU's aggregate error flag includes alarms outside the first six.
  status.master_alarm_critical_mask=0x80;
  assert(screensaver_alarm_is_critical());
  status.master_alarm_critical_mask=0;
  assert(!screensaver_alarm_is_critical());
  status.master_alarm_valid=false;
  assert(screensaver_alarm_count()==0 && !screensaver_alarm_is_critical());
  status.master_alarm_valid=true;
  status.master_alarm_critical_mask=0xAA;
  verify_scroll(total);
  // A changed alarm past item six starts a new coherent cache even at the same total.
  const uint32_t previous=status.master_alarm_pages.generation;
  m.registry_.at(ModuleRegistry::MAX_MODULES-1).io_fault_mask=10;
  m.buildDisplayAlarmSnapshot(false,snapshot);
  assert(snapshot.alarm_count==total && snapshot.signature!=previous);
  m.sendDisplayAlarms(0x20,snapshot);deliver(captured);
  assert(status.master_alarm_pages.available==6 && status.master_alarm_pages.generation!=previous);
  for(auto& packet:packets)deliver(packet);
  const auto saved=status;
  for(unsigned n=0;n<packets.back().size();++n) {
    auto broken=packets.back();broken.resize(n);
    if(n==40) continue; // A valid older-MCU packet with no extension.
    deliver(broken);assert(response!=STATUS_OK);
    assert(status.master_alarm_pages.generation==saved.master_alarm_pages.generation);
    assert(status.master_alarm_pages.available==saved.master_alarm_pages.available);
  }
  auto invalid=packets[0];invalid[40+2]=101;deliver(invalid);assert(response!=STATUS_OK);
  invalid=packets[0];invalid[40+3]=100;deliver(invalid);assert(response!=STATUS_OK);
  invalid=packets[0];invalid[40+9+3]=2;deliver(invalid);assert(response!=STATUS_OK);
  invalid=packets[0];invalid[2]=7;deliver(invalid);assert(response!=STATUS_OK);
  // Compact DISPLAY_STATUS updates must preserve completed, matching pages.
  status.master_alarm_pages.syncLegacy(status.master_alarm_count,6,status.master_alarm_critical_mask,
    status.master_alarm_addr,status.master_alarm_type,status.master_alarm_code,status.master_alarm_value);
  assert(status.master_alarm_pages.available==total);
  auto legacy=packets[0];legacy.resize(40);deliver(legacy);assert(response==STATUS_OK && !status.master_alarm_pages.active);
  lv_update_alarm_center();assert(active_alarm_count==total); // Older MCU still works, with a pending-details row.
  for(auto& packet:packets)deliver(packet);
  MasterScheduler empty;assert(empty.registry_.begin());
  empty.buildDisplayAlarmSnapshot(false,snapshot);empty.sendDisplayAlarms(0x20,snapshot);deliver(captured);
  list.scroll=9000;lv_update_alarm_center();assert(list.scroll==0 && active_alarm_count==0 && !rows[0].hidden);
  assert(rows[0].border==0x2DFF88);for(unsigned i=1;i<8;++i)assert(rows[i].hidden);
  status.master_alarm_critical_mask=0x80;
  assert(screensaver_alarm_count()==0 && !screensaver_alarm_is_critical());
  auto* only=empty.registry_.upsert(0x50);only->online=false;
  empty.buildDisplayAlarmSnapshot(false,snapshot);empty.sendDisplayAlarms(0x20,snapshot);deliver(captured);
  lv_update_alarm_center();assert(active_alarm_count==1 && status.master_alarm_pages.available==1 && list.scroll==0);
  online=false;lv_update_alarm_center();assert(active_alarm_count==1 && rows[0].border==0xFF4D5E);
  assert(screensaver_alarm_count()==1 && screensaver_alarm_is_critical());
  // Check the complete fixed cache boundary independently of today's 32-module MCU limit.
  ofe_display_alarms::Cache maximum;
  auto page=[](unsigned start,unsigned count,uint32_t generation=1) {
    std::vector<uint8_t> bytes={0xAC,1,100,uint8_t(start),uint8_t(count),uint8_t(generation),uint8_t(generation>>8),0,0};
    for(unsigned i=start;i<start+count;++i) {
      bytes.insert(bytes.end(),{uint8_t(i),3,2,uint8_t(i%2),uint8_t(i),0});
    }
    return bytes;
  };
  auto last=page(96,4);assert(maximum.apply(last.data(),last.size()) && maximum.available==0);
  for(unsigned i=0;i<96;i+=6) {auto data=page(i,6);assert(maximum.apply(data.data(),data.size()));}
  assert(maximum.available==100 && maximum.items[99].addr==99);
  auto next=page(0,6,2);assert(maximum.apply(next.data(),next.size()) && maximum.available==6);
  auto bad=page(99,2);assert(!maximum.apply(bad.data(),bad.size()) && maximum.available==6);
  assert(!ofe_display_alarms::Cache::valid(nullptr,99));
  puts("PASS: actual sender/parser, ACK cursor, 32/64 alarms, loss/reorder/duplicate/malformed pages, old peers, virtual scroll, shrink, themes, DE/EN and MCU loss");
}
