#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <mutex>
#include <new>
#include "OfeDisplayStatusExchange.h"

TaskHandle_t xTaskGetCurrentTaskHandle() { return reinterpret_cast<void*>(1); }
SemaphoreHandle_t xSemaphoreCreateMutex() { return new std::mutex; }
int xSemaphoreTake(SemaphoreHandle_t p,uint32_t timeout) {
  auto& mutex=*static_cast<std::mutex*>(p);
  if(!timeout) return mutex.try_lock()?pdTRUE:0;
  mutex.lock(); return pdTRUE;
}
void xSemaphoreGive(SemaphoreHandle_t p) { static_cast<std::mutex*>(p)->unlock(); }

#ifndef RGB
#define RGB 0
#endif

// Host adapters only: allocation/OTA/editor policy comes from production.inc.h.
static constexpr unsigned MALLOC_CAP_INTERNAL=1, MALLOC_CAP_SPIRAM=2, MALLOC_CAP_8BIT=4;
static constexpr size_t DISPLAY_MODULE_CAPACITY=96, DISPLAY_UNIVERSAL_MODULE_CACHE_MAX=4;
static int allocation_call=0, fail_at=-1, fail_count=0;
static std::vector<void*> allocations;
static std::vector<unsigned> allocation_caps;
static void* heap_caps_calloc(size_t count,size_t size,unsigned caps) {
  allocation_caps.push_back(caps);
  const int call=allocation_call++;
  if(call>=fail_at && call<fail_at+fail_count) return nullptr;
  void* p=std::calloc(count,size); assert(p); allocations.push_back(p); return p;
}
template<class... T> static void debug_printf(const char*,T...) {}
struct SerialStub { template<class... T> void printf(const char*,T...) {} } Serial;
struct DisplayStatus { uint8_t bytes[64]; };
struct DisplayModuleSummary { uint8_t bytes[32]; };
struct DisplayUniversalModuleCache { uint8_t bytes[128]; };
struct DisplayModuleDetail { bool valid; uint8_t addr,type; uint32_t caps; uint8_t bytes[64]; };
static DisplayStatus* last_drawn_status_psram=nullptr;
using DisplayStatusExchange=OfeDisplayStatusExchange<DisplayStatus,DisplayModuleSummary,DISPLAY_MODULE_CAPACITY>;
static DisplayStatusExchange status_exchange;
static DisplayStatusExchange::State* status_model=nullptr;
#if RGB
static DisplayStatusExchange::State* status_gui=nullptr;
#else
static DisplayStatusExchange::State status_gui_storage;
static DisplayStatusExchange::State* status_gui=&status_gui_storage;
#endif
static DisplayUniversalModuleCache* universal_module_cache=nullptr;
static DisplayModuleDetail *selected_module_psram=nullptr,*detail_parse_scratch_psram=nullptr;
struct Exchange {bool begin(DisplayModuleDetail* p) {return p != nullptr;}} detail_exchange;
#define selected_module (*selected_module_psram)
#define detail_parse_scratch (*detail_parse_scratch_psram)
struct Frame { uint16_t len=0; uint8_t payload[196]{}; };
static constexpr uint8_t STATUS_OK=0,STATUS_BUSY=1,STATUS_BAD_LEN=2,STATUS_BAD_VALUE=3;
static uint8_t response=255;
static int parses=0,publications=0;
static bool parse_ok=true;
static void send_status_response(const Frame&,uint8_t s) { response=s; }
static bool parse_display_module_detail_record(const Frame&,uint16_t,DisplayModuleDetail& m) {
  ++parses; assert(&m==detail_parse_scratch_psram); return parse_ok;
}
static void apply_display_module_detail(DisplayModuleDetail&) { ++publications; }

#if RGB
static constexpr size_t FW_UPDATE_WRITE_BUFFER_SIZE=4096,UPDATE_SIZE_UNKNOWN=SIZE_MAX;
static uint8_t* fw_update_write_buffer=nullptr;
static size_t fw_update_write_len=0;
static std::atomic<uint32_t> fw_update_reboot_ms{0},fw_update_size{0},fw_update_offset{0};
static bool fw_update_active=false;
static uint32_t fw_update_started_ms=0,fw_update_last_draw_ms=0;
static uint8_t fw_update_last_draw_percent=255,fw_update_last_draw_target=255,module_addr=0x40;
struct Writer {
  unsigned begins=0,writes=0; bool write_ok=true;
  std::vector<uint8_t> image;
  bool begin(size_t) { ++begins; return true; }
  size_t write(const uint8_t* p,size_t n) {
    ++writes; assert(p); if(!write_ok) return 0;
    image.insert(image.end(),p,p+n); return n;
  }
} display_firmware_writer;
struct Wifi { unsigned begins=0,finishes=0;
  bool beginUpdate() { ++begins; return true; }
  void finishUpdate() { ++finishes; }
} display_wifi;
struct Esp { uint32_t getFreeSketchSpace() { return 1024*1024; } } ESP;
static uint32_t get_u32_le(const uint8_t* p) { return p[0]|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24; }
static uint32_t millis() { return 123; }
static void delay(unsigned) {}
static void fw_update_touch() {}
static bool ui_needs_defer() { return true; }
static void lvgl_timer_handler_profiled() {}
static void lvgl_flush_canvas_if_dirty(bool) {}
static void draw_update_progress_throttled(uint8_t,uint8_t,const char*,bool=false) {}
#if P4
#include "OfeP4FirmwareGuard.h"
static OfeP4FirmwareGuard p4_firmware_guard;
#endif
#endif

struct lv_obj_t { lv_obj_t* parent=nullptr; bool alive=true,hidden=false; std::string text="55"; };
using lv_event_code_t=int;
struct lv_event_t { lv_event_code_t code; };
static constexpr int LV_EVENT_READY=1,LV_EVENT_CANCEL=2,LV_OBJ_FLAG_HIDDEN=1;
static constexpr uint8_t NUMERIC_FIELD_NONE=0,NUMERIC_FIELD_JBC_POWER=1,
  NUMERIC_FIELD_JBC_DELAY_WORK=2,NUMERIC_FIELD_JBC_DELAY_STAND=3,NUMERIC_FIELD_AFTER_POWER=4;
static constexpr uint8_t DISPLAY_EVENT_NONE=0,DISPLAY_EVENT_JBC_POWER_SET=1,
  DISPLAY_EVENT_JBC_DELAY_WORK_SET=2,DISPLAY_EVENT_JBC_DELAY_STAND_SET=3,DISPLAY_EVENT_AFTER_POWER_SET=4;
static lv_obj_t *ui_numeric_source=nullptr,*ui_numeric_overlay=nullptr,*ui_numeric_editor=nullptr,*ui_numeric_keyboard=nullptr;
static uint8_t ui_numeric_field=NUMERIC_FIELD_NONE;
static lv_obj_t* ui_detail_controls=nullptr;
static uint8_t detail_controls_addr=0,detail_controls_type=0;
static uint32_t detail_controls_caps=0,detail_controls_signature=0,signature=1;
static unsigned commands=0,cleans=0,writes=0,deletes=0;
static int command_value=0;
static void lv_numeric_keyboard_event(lv_event_t*);
static lv_obj_t* lv_obj_get_parent(lv_obj_t* obj) { assert(obj->alive); return obj->parent; }
static void lv_obj_delete(lv_obj_t* obj) {
  assert(obj->alive); ++deletes;
  // A callback re-entering during deletion must already see a cancelled editor.
  assert(!ui_numeric_overlay && !ui_numeric_source && !ui_numeric_editor && !ui_numeric_keyboard);
  assert(ui_numeric_field==NUMERIC_FIELD_NONE);
  lv_event_t ready{LV_EVENT_READY}; lv_numeric_keyboard_event(&ready);
  obj->alive=false;
}
static void lv_obj_clean(lv_obj_t* obj) {
  ++cleans;
  for(auto* p=ui_numeric_source;p;p=p->parent) assert(p!=obj);
}
static void lv_obj_set_y(lv_obj_t*,uint16_t) {}
static void lv_obj_set_height(lv_obj_t*,uint16_t) {}
static bool lv_obj_has_flag(lv_obj_t* obj,int) { return obj->hidden; }
static uint16_t lv_detail_controls_y() { return 10; }
static uint16_t lv_detail_controls_h() { return 80; }
static uint32_t selected_universal_controls_signature() { return signature; }
static lv_event_code_t lv_event_get_code(lv_event_t* e) { return e->code; }
static const char* lv_textarea_get_text(lv_obj_t* obj) { assert(obj->alive); return obj->text.c_str(); }
static void lv_textarea_set_text(lv_obj_t* obj,const char* text) { assert(obj->alive); ++writes; obj->text=text; }
static void queue_display_event(uint8_t,int16_t value) { ++commands; command_value=value; }
static int extractor_power_min_percent() { return 10; }
#define constrain(v,lo,hi) ((v)<(lo)?(lo):((v)>(hi)?(hi):(v)))
struct String : std::string { explicit String(int32_t n):std::string(std::to_string(n)) {} };

#include "production.inc.h"

static void reset_allocations() {
  for(void* p:allocations) std::free(p);
  allocations.clear(); allocation_caps.clear(); allocation_call=0; fail_at=-1; fail_count=0;
  last_drawn_status_psram=nullptr; status_model=nullptr;
  universal_module_cache=nullptr; selected_module_psram=detail_parse_scratch_psram=nullptr;
#if RGB
  status_gui=nullptr;
  fw_update_write_buffer=nullptr;
#endif
}
static void test_allocations() {
  // Test the real allocator's preferred and alternate memory pools.
  for(bool internal:{false,true}) {
    reset_allocations(); fail_at=0; fail_count=1;
    assert(alloc_cache(16,1,"fault",internal)); assert(allocation_call==2);
    assert(allocation_caps[0]==((internal?MALLOC_CAP_INTERNAL:MALLOC_CAP_SPIRAM)|MALLOC_CAP_8BIT));
    assert(allocation_caps[1]==((internal?MALLOC_CAP_SPIRAM:MALLOC_CAP_INTERNAL)|MALLOC_CAP_8BIT));
    reset_allocations(); fail_at=0; fail_count=2;
    assert(!alloc_cache(16,1,"fault",internal)); assert(allocation_call==2);
  }
  reset_allocations(); assert(init_psram_caches()); const int slots=allocation_call;
  assert(slots==(RGB?7:4));
  for(int slot=0;slot<slots;++slot) {
    for(int failures:{1,2}) {
      reset_allocations(); fail_at=slot; fail_count=failures;
      // The first two RGB slots are snapshots, followed by optional OTA staging.
      const bool optional=RGB && slot==2;
      assert(init_psram_caches()==(failures==1 || optional));
      auto* retained=selected_module_psram;
      const int before=allocation_call;
      const size_t alive=allocations.size();
      fail_count=0; assert(init_psram_caches());
      if(retained) assert(selected_module_psram==retained);
      assert(allocation_call-before==size_t(slots)-alive);
      assert(allocations.size()==size_t(slots));
    }
  }
  reset_allocations(); fail_at=0; fail_count=100;
  assert(!init_psram_caches()); assert(allocations.empty());
  fail_count=0; assert(init_psram_caches());
  std::puts("PASS: production allocator/init, both pools, every cache failure, optional staging, partial retry");
}
static void test_detail_handler() {
  Frame req; req.len=2; req.payload[0]=1; req.payload[1]=1;
  auto* scratch=detail_parse_scratch_psram; auto* selected=selected_module_psram;
  for(bool missing_scratch:{false,true}) {
    detail_parse_scratch_psram=missing_scratch?nullptr:scratch;
    selected_module_psram=missing_scratch?selected:nullptr;
    parses=publications=0; handle_display_module_detail(req);
    assert(response==STATUS_BUSY && !parses && !publications);
  }
  detail_parse_scratch_psram=scratch; selected_module_psram=selected;
  parse_ok=false; handle_display_module_detail(req); assert(response==STATUS_BAD_LEN && !publications);
  parse_ok=true; handle_display_module_detail(req); assert(response==STATUS_OK && publications==1);
  req.len=1; handle_display_module_detail(req); assert(response==STATUS_BAD_LEN);
  req.len=2; req.payload[0]=2; handle_display_module_detail(req); assert(response==STATUS_BAD_VALUE);
  req.payload[0]=1; req.payload[1]=0; handle_display_module_detail(req); assert(response==STATUS_OK);
}
static void test_editor() {
  lv_obj_t screen,controls,nested,source,overlay,editor,keyboard,home;
  controls.parent=&screen; nested.parent=&controls; source.parent=&nested; home.parent=&screen;
  ui_detail_controls=&controls; selected_module.valid=true; selected_module.addr=0x20;
  selected_module.type=1; selected_module.caps=1;
  auto open=[&](lv_obj_t* src) {
    overlay.alive=true; ui_numeric_source=src; ui_numeric_overlay=&overlay;
    ui_numeric_editor=&editor; ui_numeric_keyboard=&keyboard; ui_numeric_field=NUMERIC_FIELD_JBC_POWER;
  };
  lv_build_detail_controls();
  for(int reason=0;reason<5;++reason) {
    source.parent=reason%2?&controls:&nested; open(&source);
    const auto before=cleans;
    lv_build_detail_controls(); assert(cleans==before && ui_numeric_source==&source);
    switch(reason) {
      case 0: ++selected_module.caps; break;
      case 1: ++selected_module.type; break;
      case 2: ++selected_module.addr; break;
      case 3: ++signature; break;
      case 4: controls.hidden=true; break;
    }
    lv_build_detail_controls();
    assert(cleans==before+1 && !ui_numeric_source && !ui_numeric_editor && !ui_numeric_overlay);
    lv_event_t late{LV_EVENT_READY}; lv_numeric_keyboard_event(&late); assert(!commands && !writes);
    controls.hidden=false;
  }
  open(&home); ++signature; lv_build_detail_controls();
  assert(ui_numeric_source==&home && ui_numeric_overlay==&overlay);
  editor.text="9999"; lv_event_t ready{LV_EVENT_READY}; lv_numeric_keyboard_event(&ready);
  assert(commands==1 && writes==1 && command_value==100 && home.text=="100");
  open(&source); lv_event_t cancel{LV_EVENT_CANCEL}; lv_numeric_keyboard_event(&cancel);
  assert(!ui_numeric_source && commands==1 && writes==1);
  open(&source); selected_module.valid=false; const auto before=cleans;
  lv_build_detail_controls(); assert(cleans==before && ui_numeric_source==&source);
  selected_module.valid=true; ui_detail_controls=nullptr; lv_build_detail_controls();
  assert(cleans==before && ui_numeric_source==&source); lv_numeric_hide();
  std::puts("PASS: production editor cleanup, rebuild/no-op, nested/direct source, Home preservation, late/reentrant READY");
}
#if RGB
static void test_ota() {
  auto* buffer=fw_update_write_buffer; fw_update_write_buffer=nullptr;
  Frame begin; begin.len=4; begin.payload[0]=64;
  fw_update_size=17; fw_update_offset=9; fw_update_started_ms=77; fw_update_write_len=5;
  handle_fw_begin(begin);
  assert(response==STATUS_BUSY && !display_firmware_writer.begins && !display_wifi.begins);
  assert(fw_update_size==17 && fw_update_offset==9 && fw_update_started_ms==77 && fw_update_write_len==5);
  uint8_t bad[24]{};
  assert(!fw_update_buffer_append(bad,sizeof(bad)) && fw_update_write_len==5);
  assert(!fw_update_buffer_flush() && !display_firmware_writer.writes);
  fw_update_write_len=0; assert(!fw_update_buffer_flush());
  fw_update_write_buffer=buffer; handle_fw_begin(begin);
  assert(response==STATUS_OK && fw_update_active && display_wifi.begins==1 && display_firmware_writer.begins==1);
  std::vector<uint8_t> data(8193,0x42); data[0]=0xE9; data[1]=1; data[2]=0; data[12]=0x12; data[13]=0;
  assert(!fw_update_buffer_append(nullptr,1));
  assert(fw_update_buffer_append(data.data(),data.size())); assert(fw_update_buffer_flush());
  assert(display_firmware_writer.image==data);
  assert(fw_update_buffer_append(data.data(),1)); display_firmware_writer.write_ok=false;
  const auto pending=fw_update_write_len; assert(!fw_update_buffer_flush() && fw_update_write_len==pending);
  std::puts("PASS: production RGB OTA null staging rejection before ownership/state, append/flush, full transfer/write failure");
}
#endif
int main() {
  test_allocations(); test_detail_handler(); test_editor();
#if RGB
  test_ota();
#endif
  reset_allocations();
}
