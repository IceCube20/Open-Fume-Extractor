#include <cassert>
#include <cstring>
#include <cstdio>
#include "FanIoHardwareConfig.h"
using namespace ofe_fanio;
static HardwareConfig hw_config;
static uint32_t now_ms=0,last_rpm_ms=0,tacho_edges=0,last_tacho_edges=0,fan_demand_since_ms=0;
static uint16_t fan_rpm=0,fault_mask=0;
static bool fan_demand_active=false;
static const uint16_t FAULT_NO_TACH=0x100,FAULT_LOW_RPM=0x400;
#define FAN_TACHO_STALL_TIMEOUT_MS 2500UL
static uint32_t millis(){return now_ms;}
struct Frame {uint8_t len=0;uint8_t payload[32]{};};
enum {STATUS_OK,STATUS_BAD_LEN,STATUS_BAD_VALUE};
static int response=STATUS_OK;
static void send_status_response(const Frame&,int status){response=status;}
static uint16_t get_u16_le(const uint8_t* p){return p[0]|uint16_t(p[1])<<8;}
static bool fan_pwm_frequency_valid(uint16_t hz){return hz>=10&&hz<=30000;}
#include "generated_rpm.inc.h"
static void checkRpm(){
  defaults(hw_config,false);hw_config.fan_min_rpm=600;
  fan_demand_active=true;fan_demand_since_ms=100;last_rpm_ms=100;
  auto sample=[](uint32_t ms,uint32_t pulses){now_ms=ms;tacho_edges+=pulses;update_rpm();};
  sample(1100,8);assert(fan_rpm==240&&fault_mask==0);
  sample(2100,8);assert(fault_mask==0);
  sample(3100,8);assert(fault_mask==FAULT_LOW_RPM);
  sample(4100,20);assert(fan_rpm==600&&fault_mask==0);
  sample(5100,0);assert(fault_mask==FAULT_NO_TACH);
  sample(6100,24);assert(fault_mask==0);
  hw_config.fan_min_rpm=0;sample(7100,1);assert(fan_rpm==30&&fault_mask==0);
  sample(8100,0);assert(fault_mask==FAULT_NO_TACH);
  fan_demand_active=false;sample(9100,0);assert(fault_mask==0);
  fan_demand_active=true;hw_config.fan_tacho_pin=PIN_UNUSED;fault_mask=FAULT_LOW_RPM|FAULT_NO_TACH;
  sample(9200,0);assert(fan_rpm==0&&fault_mask==0);
  hw_config.fan_tacho_pin=21;hw_config.fan_min_rpm=65535;sample(10200,2185);
  assert(fan_rpm==65535&&fault_mask==0);
  fan_demand_since_ms=0xFFFFFF00UL;last_rpm_ms=fan_demand_since_ms;
  sample(fan_demand_since_ms+uint32_t(3000),1);assert(fault_mask==FAULT_LOW_RPM);
}
static void checkWire(){
  HardwareConfig next;defaults(next,false);next.fan_min_rpm=1250;
  Frame req;req.payload[1]=18;req.payload[2]=19;req.payload[3]=21;req.payload[4]=1;req.payload[6]=2;
  req.payload[7]=0xE8;req.payload[8]=3;req.payload[9]=2;req.payload[12]=10;req.payload[13]=100;
  uint16_t hz=1000;
  for(uint8_t len:{uint8_t(7),uint8_t(9),uint8_t(14)}){
    req.len=len;response=STATUS_OK;stage_fan(req,next,hz);
    assert(response==STATUS_OK&&next.fan_min_rpm==1250);
  }
  for(uint16_t rpm:{uint16_t(0),uint16_t(1),uint16_t(1250),uint16_t(65535)}){
    req.len=16;req.payload[14]=uint8_t(rpm);req.payload[15]=uint8_t(rpm>>8);
    response=STATUS_OK;stage_fan(req,next,hz);assert(response==STATUS_OK&&next.fan_min_rpm==rpm);
  }
  for(uint8_t len:{uint8_t(6),uint8_t(8),uint8_t(10),uint8_t(15),uint8_t(17)}){
    const auto before=next;req.len=len;response=STATUS_OK;stage_fan(req,next,hz);
    assert(response==STATUS_BAD_LEN&&!memcmp(&before,&next,sizeof(next)));
  }
}
int main(){
  checkRpm();checkWire();
  for(bool pro:{false,true}){
    HardwareConfig cfg;defaults(cfg,pro);assert(validate(cfg,pro));assert(cfg.leds.pin==PIN_UNUSED);
    HardwareConfigV3 old{};memcpy(&old,&cfg,offsetof(HardwareConfigV3,checksum));old.version=3;old.size=sizeof(old);
    copyName(old.inputs[0].name,"Workbench");old.checksum=checksumBytes(&old,offsetof(HardwareConfigV3,checksum));
    Preferences prefs;prefs.begin(pro?"pro":"fan",false);prefs.putBytes("hwcfg",&old,sizeof(old));
    HardwareConfig migrated;assert(load(prefs,migrated,pro));assert(!strcmp(migrated.inputs[0].name,"Workbench"));
    assert(migrated.leds.pin==PIN_UNUSED);assert(validate(migrated,pro));
    cfg=migrated;cfg.leds.pin=4;cfg.checksum=checksum(cfg);assert(!validate(cfg,pro));
    cfg.leds.pin=cfg.outputs[0].pin;cfg.checksum=checksum(cfg);assert(!validate(cfg,pro));
    uint8_t freePin=PIN_UNUSED;
    for(uint8_t pin=0;pin<=33;++pin){cfg.leds.pin=pin;cfg.checksum=checksum(cfg);if(validate(cfg,pro)){freePin=pin;break;}}
    assert(freePin!=PIN_UNUSED);
    auto& last=cfg.leds.channels[31];last.enabled=1;last.first=0;last.count=128;cfg.leds.count=128;cfg.checksum=checksum(cfg);
    assert(validate(cfg,pro));assert(ledEnabledMask(cfg.leds)==0x80000000UL);
    last.count=129;cfg.checksum=checksum(cfg);assert(!validate(cfg,pro));last.count=128;
    last.effect=1;last.period_ms=1000;assert(ledLevel(last,0)==255);assert(ledLevel(last,500)==0);
    last.effect=2;assert(ledLevel(last,0)==0);assert(ledLevel(last,500)==255);assert(ledLevel(last,1000)==0);
    last.period_ms=99;assert(!ledValidate(cfg.leds));last.period_ms=1000;
    cfg.leds.channel_brightness[31]=17;
    cfg.checksum=checksum(cfg);assert(save(prefs,cfg,pro));assert(load(prefs,migrated,pro));assert(migrated.leds.channels[31].enabled);
    assert(migrated.leds.channel_brightness[31]==17);
    // Build a byte-exact old V4 record and migrate without losing GPIOs or LED zones.
    HardwareConfigV4 old4{};
    memcpy(&old4,&cfg,offsetof(HardwareConfigV4,leds));memcpy(&old4.leds,&cfg.leds,sizeof(old4.leds));
    old4.version=4;old4.size=sizeof(old4);old4.checksum=checksumBytes(&old4,offsetof(HardwareConfigV4,checksum));
    prefs.putBytes("hwcfg",&old4,sizeof(old4));assert(load(prefs,migrated,pro));
    assert(migrated.version==6&&migrated.leds.channels[31].enabled&&migrated.leds.channels[31].count==128);
    assert(!strcmp(migrated.inputs[0].name,"Workbench")&&migrated.leds.pin==freePin);
    assert(!memcmp(&migrated.inputs,&old4.inputs,offsetof(HardwareConfigV4,leds)-offsetof(HardwareConfigV4,inputs)));
    assert(!memcmp(&migrated.leds,&old4.leds,sizeof(old4.leds)));
    for(uint8_t brightness:migrated.leds.channel_brightness)assert(brightness==100);
    assert(prefs.getBytesLength("hwcfg")==sizeof(old4)); // Loading does not rewrite NVS.
    migrated.leds.channel_brightness[31]=0;assert(save(prefs,migrated,pro));
    HardwareConfig restored;assert(load(prefs,restored,pro)&&restored.leds.channel_brightness[31]==0);
    HardwareConfigV5 old5{};
    memcpy(&old5,&restored,offsetof(HardwareConfigV5,leds)+sizeof(LedStripConfig));
    old5.version=5;old5.size=sizeof(old5);
    // Historical padding is not a configured RPM threshold.
    const size_t old5End=offsetof(HardwareConfigV5,leds)+sizeof(LedStripConfig);
    memset(reinterpret_cast<uint8_t*>(&old5)+old5End,0xAB,offsetof(HardwareConfigV5,checksum)-old5End);
    old5.checksum=checksumBytes(&old5,offsetof(HardwareConfigV5,checksum));
    prefs.putBytes("hwcfg",&old5,sizeof(old5));assert(load(prefs,migrated,pro));
    assert(validate(migrated,pro)&&migrated.fan_min_rpm==0);
    assert(!memcmp(&migrated.leds,&old5.leds,sizeof(old5.leds)));
    assert(!strcmp(migrated.inputs[0].name,"Workbench"));
    assert(prefs.getBytesLength("hwcfg")==sizeof(old5));
    for(uint16_t rpm:{uint16_t(0),uint16_t(1),uint16_t(1250),uint16_t(65535)}){
      migrated.fan_min_rpm=rpm;assert(save(prefs,migrated,pro));
      assert(load(prefs,restored,pro)&&restored.fan_min_rpm==rpm);
    }
    old5.checksum^=1;prefs.putBytes("hwcfg",&old5,sizeof(old5));
    assert(!load(prefs,migrated,pro)&&migrated.fan_min_rpm==0);
    restored.leds.channel_brightness[31]=101;restored.checksum=checksum(restored);assert(!validate(restored,pro));
    old4.checksum^=1;prefs.putBytes("hwcfg",&old4,sizeof(old4));assert(!load(prefs,restored,pro));
    for(uint8_t brightness:restored.leds.channel_brightness)assert(brightness==100);
    old.checksum^=1;prefs.putBytes("hwcfg",&old,sizeof(old));assert(!load(prefs,migrated,pro));assert(migrated.leds.pin==PIN_UNUSED);
  }
  puts("PASS: V3/V4/V5-to-V6 migration, old padding, RPM persistence/boundaries, corrupt storage and LED dimming");
}
