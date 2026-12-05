#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace universal {
#include "universal.inc.h"

static void test() {
  // Put the terminating NUL at the last readable byte, not in padded storage.
  SYSTEM_INFO info; GetSystemInfo(&info);
  const size_t page = info.dwPageSize;
  char* memory = static_cast<char*>(VirtualAlloc(nullptr, page*2, MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE));
  assert(memory);
  DWORD previous;
  assert(VirtualProtect(memory+page, page, PAGE_NOACCESS, &previous));
  for (const char* bad : {"0x", "0X", "0xF", "F", "?", "00 0x", "0x ", "{", "{value:", "{value:u16le}", "00 0xA"}) {
    char* text = memory+page-strlen(bad)-1;
    memcpy(text, bad, strlen(bad)+1);
    uint8_t out[16], masks[16], length;
    assert(!parse_hex_sequence(text, out, sizeof(out), length, true, masks));
    if (strcmp(bad, "{value:u16le}") != 0)
      assert(!binary_build_template(text, 0x1234, out, sizeof(out), length));
  }
  assert(VirtualFree(memory, 0, MEM_RELEASE));
  uint8_t out[8]{}, masks[8]{}, length;
  assert(parse_hex_sequence("0x12,ab:CD-00_ff\t99", out, 8, length, false, masks));
  const uint8_t expected[] = {0x12,0xAB,0xCD,0,0xFF,0x99};
  assert(length==6 && !memcmp(out, expected, 6));
  assert(parse_hex_sequence("12 ?? 34", out, 8, length, true, masks));
  assert(length==3 && masks[0]==255 && masks[1]==0 && masks[2]==255);
  assert(!parse_hex_sequence("??", out, 8, length, false, nullptr));
  assert(parse_hex_sequence("", out, 8, length, false, nullptr) && length==0);
  assert(parse_hex_sequence("12", out, 1, length, false, nullptr) && length==1);
  assert(!parse_hex_sequence("12 34", out, 1, length, false, nullptr));
  assert(binary_build_template("AA {value:u16le} 0xBB", 0x1234, out, 8, length));
  const uint8_t templ[] = {0xAA,0x34,0x12,0xBB};
  assert(length==4 && !memcmp(out, templ, 4));
  assert(!binary_build_template("{value:u32be}", 1, out, 3, length));
  assert(!binary_build_template("{wrong:u8}", 1, out, 8, length));
  std::cout << "PASS: production hex/template parsers, guarded-page truncation, valid bytes/wildcards/templates and capacity\n";
}
}

namespace modbus {
static uint32_t now=1234, local_tx_count, last_local_tx_ms;
static char last_local_tx_text[64];
static unsigned previews, traces;
static std::vector<uint8_t> trace_bytes;
struct Serial {
  size_t limit=256;
  unsigned calls=0, flushes=0;
  std::vector<uint8_t> bytes;
  size_t write(const uint8_t* p, size_t n) {
    ++calls; n=std::min(n,limit); bytes.assign(p,p+n); return n;
  }
  void flush() {++flushes;}
} LOCAL;
struct TxQueue {
  bool busy()const{return false;}
  bool submit(const uint8_t* p,unsigned n){return p&&n&&LOCAL.write(p,n)==n;}
} local_tx;
static uint32_t millis() {return now;}
// CRC calculation is not under test here; a fixed CRC checks forwarding/order.
static uint16_t crc16_modbus(const uint8_t*, uint8_t) {return 0xBEEF;}
static void bytes_preview(const uint8_t*, uint8_t, char*, size_t) {++previews;}
static void trace_log(uint8_t, uint8_t, uint8_t, const uint8_t* p, uint8_t n) {
  ++traces; trace_bytes.assign(p,p+n);
}
struct Frame {uint8_t len=0, payload[256]{};};
enum : uint8_t {STATUS_OK, STATUS_BAD_LEN, STATUS_NOT_SUPPORTED, STATUS_BUSY};
static uint8_t response;
static void send_status_response(const Frame&, uint8_t code) {response=code;}
struct ProfileEntity {uint8_t id=20, slave=1; uint16_t reg=0x1234;};
static ProfileEntity* profile_find_entity(uint8_t) {return nullptr;}
static bool profile_send_entity(ProfileEntity&, const uint8_t*, uint8_t) {return false;}
static bool trace_enabled;
static void trace_clear() {}
static uint8_t pending_modbus_entity_id, modbus_slave=1, pending_modbus_func, pending_modbus_slave;
static uint16_t pending_modbus_reg, pending_modbus_value;
static uint32_t pending_modbus_ms, modbus_recovery_ms;
static bool modbus_recovering;
static bool modbus_func_is_read(uint8_t fc) {return fc>=1 && fc<=4;}
#include "modbus.inc.h"

static void reset() {
  LOCAL=Serial{}; local_tx_count=last_local_tx_ms=previews=traces=0;
  pending_modbus_entity_id=0; modbus_recovering=false; trace_bytes.clear();
}
static Frame command(uint8_t id, uint8_t n) {
  Frame f; f.len=n+2; f.payload[0]=id; f.payload[1]=n;
  for (unsigned i=0;i<n;++i) f.payload[i+2]=uint8_t(i);
  return f;
}
static void test() {
  reset(); auto f=command(11,94); handle_entity_set(f);
  assert(response==STATUS_OK && LOCAL.bytes.size()==96 && local_tx_count==1);
  assert(LOCAL.bytes[94]==0xEF && LOCAL.bytes[95]==0xBE);
  for (unsigned n : {0U,95U,96U,97U,190U}) {
    reset(); handle_entity_set(command(11,uint8_t(n)));
    assert(response!=STATUS_OK && !LOCAL.calls && !LOCAL.flushes && !traces);
  }
  for (uint8_t id : {uint8_t(10),uint8_t(11)}) {
    for (size_t limit : {size_t(0),size_t(2)}) {
      reset(); LOCAL.limit=limit; handle_entity_set(command(id,8));
      assert(response==STATUS_BUSY && !local_tx_count && !LOCAL.flushes);
      assert(trace_bytes.empty() && !last_local_tx_ms);
    }
    reset(); handle_entity_set(command(id,8));
    assert(response==STATUS_OK && local_tx_count==1 && previews==1 && traces==1);
    reset(); handle_entity_set(command(id,0)); assert(response!=STATUS_OK && !LOCAL.calls);
  }
  reset(); f=command(11,8); --f.len; handle_entity_set(f);
  assert(response==STATUS_BAD_LEN && !LOCAL.calls);
  reset(); assert(!local_send_raw(nullptr,8) && !local_send_line(nullptr,8) && !LOCAL.calls);
  ProfileEntity entity;
  reset(); LOCAL.limit=3; assert(!modbus_send_request(entity,6,45));
  assert(!pending_modbus_entity_id && modbus_recovering && modbus_recovery_ms==now);
  assert(!modbus_send_request(entity,6,45) && LOCAL.calls==1);
  reset(); assert(modbus_send_request(entity,6,45));
  assert(pending_modbus_entity_id==20 && pending_modbus_value==45 && pending_modbus_ms==now);
  assert(!modbus_send_request(entity,6,45) && LOCAL.calls==1);
  reset(); entity.slave=248; assert(!modbus_send_request(entity,6,45) && !LOCAL.calls);
  std::cout << "PASS: production Modbus size/CRC capacity, partial/failed writes, command replies, pending ownership/recovery\n";
}
}

namespace pressure {
namespace ofe_fanio {
constexpr uint8_t PRESSURE_SDP3X=2, PIN_UNUSED=255, CHANNEL_ENABLED=1, CHANNEL_PULL_UP=2,
  FAN_PWM_ACTIVE_LOW=1, FAN_PWM_OPEN_DRAIN=2, MAX_INPUTS=2, MAX_OUTPUTS=2;
struct ChannelConfig {uint8_t flags=0, pin=PIN_UNUSED;};
static uint16_t enabledMask(const ChannelConfig*, uint8_t) {return 0;}
}
struct Config {
  uint8_t pressure_type=ofe_fanio::PRESSURE_SDP3X, pressure_pin_a=4, pressure_pin_b=5, pressure_i2c_address=0x21;
  uint8_t fan_flags=1, fan_tacho_pin=255, fan_enable_pin=4, fan_pwm_pin=255, fan_pwm_flags=0;
  ofe_fanio::ChannelConfig inputs[2], outputs[2];
  int leds=0;
} hw_config;
static bool pressure_i2c_started, pressure_sensor_ok=true, dynamic_descriptor_dirty;
static uint16_t io_output_mask;
constexpr uint8_t INPUT=0, INPUT_PULLUP=1, OUTPUT=2, OUTPUT_OPEN_DRAIN=3, HIGH=1, LOW=0, FALLING=2;
static std::vector<std::string> events;
struct WireFake {
  bool active=false, end_ok=true, begin_ok=true;
  int ack=0, sda=-1, scl=-1;
  unsigned transmissions=0;
  bool end() {events.emplace_back("end"); if (!end_ok) return false; active=false; return true;}
  bool begin(int a,int b,int hz) {
    events.emplace_back("begin"); assert(!active && hz==100000);
    if (!begin_ok) return false; active=true; sda=a; scl=b; return true;
  }
  void beginTransmission(uint8_t) {assert(active); ++transmissions;}
  void write(uint8_t) {assert(active);}
  int endTransmission() {return ack;}
} Wire;
struct LedFake {void stop() {} bool configure(int) {return true;}} virtual_leds;
static void pinMode(uint8_t, uint8_t) {assert(!Wire.active); events.emplace_back("gpio");}
static void digitalWrite(uint8_t,uint8_t) {}
static int digitalPinToInterrupt(uint8_t p) {return p;}
static void detachInterrupt(int) {}
static void attachInterrupt(int, void(*)(), int) {}
static void tacho_isr() {}
static bool fan_uses_relay() {return true;}
static bool fan_uses_pwm() {return false;}
static void write_enable_pin(bool) {}
static void fan_pwm_detach() {}
static bool fan_pwm_attach(uint8_t) {return true;}
static void fan_pwm_write(uint8_t) {}
static void reset_generic_input_state() {}
static void apply_generic_outputs() {}
#include "pressure.inc.h"

static void test() {
  assert(configure_dynamic_hardware(false) && pressure_i2c_started);
  assert(Wire.sda==4 && Wire.scl==5 && events.front()=="end");
  events.clear(); hw_config.pressure_pin_a=8; hw_config.pressure_pin_b=9;
  assert(configure_dynamic_hardware(false) && pressure_i2c_started);
  assert(Wire.sda==8 && Wire.scl==9 && events.front()=="end" && events.back()=="begin");
  hw_config.pressure_type=0;
  assert(configure_dynamic_hardware(false) && !Wire.active && !pressure_i2c_started && !pressure_sensor_ok);
  hw_config.pressure_type=ofe_fanio::PRESSURE_SDP3X; Wire.begin_ok=false;
  auto count=Wire.transmissions;
  assert(configure_dynamic_hardware(false) && !pressure_i2c_started && Wire.transmissions==count);
  Wire.begin_ok=true; Wire.ack=1;
  assert(configure_dynamic_hardware(false) && Wire.active && !pressure_i2c_started);
  Wire.ack=0;
  assert(configure_dynamic_hardware(false) && pressure_i2c_started);
  events.clear(); Wire.end_ok=false;
  assert(!configure_dynamic_hardware(false) && !pressure_i2c_started);
  assert(events.size()==1 && events[0]=="end");
  Wire.end_ok=true; hw_config.pressure_pin_a=4; hw_config.pressure_pin_b=5;
  assert(configure_dynamic_hardware(false) && pressure_i2c_started && Wire.sda==4 && Wire.scl==5);
  std::cout << "PASS: production hardware reconfigure releases I2C before GPIO, pin changes, disable/re-enable, begin/ACK/end failure and rollback\n";
}
}

int main() {universal::test(); modbus::test(); pressure::test();}
