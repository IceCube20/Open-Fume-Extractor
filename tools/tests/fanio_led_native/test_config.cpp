#include <cassert>
#include <cstring>
#include <cstdio>
#include "FanIoHardwareConfig.h"
using namespace ofe_fanio;
int main(){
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
    assert(migrated.version==5&&migrated.leds.channels[31].enabled&&migrated.leds.channels[31].count==128);
    assert(!strcmp(migrated.inputs[0].name,"Workbench")&&migrated.leds.pin==freePin);
    assert(!memcmp(&migrated.inputs,&old4.inputs,offsetof(HardwareConfigV4,leds)-offsetof(HardwareConfigV4,inputs)));
    assert(!memcmp(&migrated.leds,&old4.leds,sizeof(old4.leds)));
    for(uint8_t brightness:migrated.leds.channel_brightness)assert(brightness==100);
    assert(prefs.getBytesLength("hwcfg")==sizeof(old4)); // Loading does not rewrite NVS.
    migrated.leds.channel_brightness[31]=0;assert(save(prefs,migrated,pro));
    HardwareConfig restored;assert(load(prefs,restored,pro)&&restored.leds.channel_brightness[31]==0);
    restored.leds.channel_brightness[31]=101;restored.checksum=checksum(restored);assert(!validate(restored,pro));
    old4.checksum^=1;prefs.putBytes("hwcfg",&old4,sizeof(old4));assert(!load(prefs,restored,pro));
    for(uint8_t brightness:restored.leds.channel_brightness)assert(brightness==100);
    old.checksum^=1;prefs.putBytes("hwcfg",&old,sizeof(old));assert(!load(prefs,migrated,pro));assert(migrated.leds.pin==PIN_UNUSED);
  }
  puts("PASS: V3/V4-to-V5 defaults/preservation, corrupt storage, LED31 dimming/persistence and invalid brightness");
}
