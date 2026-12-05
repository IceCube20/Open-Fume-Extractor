#include <Arduino.h>
#include <cstdio>
#define private public
#include "FanIoVirtualLeds.h"
#undef private
using namespace ofe_fanio;
int main(){
  FanIoVirtualLeds leds;leds.begin();
  LedStripConfig cfg;ledDefaults(cfg);cfg.pin=23;cfg.model=1;cfg.brightness=50;
  auto& zone=cfg.channels[0];zone.enabled=1;zone.count=8;zone.r=zone.g=zone.b=255;
  assert(leds.configure(cfg)&&allocations==1&&devices==1&&busOwned);
  assert(taskCreates==1&&!leds.mask());
  leds.allow(true);leds.setChannel(0,true);leds.tick();
  assert(!leds.dirty_&&leds.last_frame_[0]==0&&leds.last_frame_[3]==127);
  auto steady=lastWire;unsigned sent=transfers;leds.tick();assert(transfers==sent&&lastWire==steady);
  failTransfers=1;leds.setChannel(0,false);leds.tick();
  assert(leds.dirty_&&lastWire==steady&&leds.last_frame_[3]==127);
  leds.tick();assert(!leds.dirty_&&leds.last_frame_[3]==0&&lastWire!=steady);
  leds.setChannel(31,true);leds.allow(false);leds.tick();assert(!leds.mask());
  cfg.count=129;assert(!leds.configure(cfg)&&busOwned);cfg.count=8;
  assert(leds.configure(cfg)&&taskCreates==1&&!leds.mask());
  leds.stop();assert(!allocations&&!devices&&!busOwned&&pinModes[23]==INPUT_PULLDOWN&&pinLevels[23]==LOW);
  cfg.pin=255;assert(leds.configure(cfg)&&!busOwned);cfg.pin=23;
  failHeap=true;assert(!leds.configure(cfg)&&!allocations&&!busOwned);failHeap=false;
  busOwned=true;assert(!leds.configure(cfg)&&busOwned&&!allocations&&!devices);busOwned=false;
  failBus=true;assert(!leds.configure(cfg)&&!busOwned&&!allocations);failBus=false;
  failDevice=true;assert(!leds.configure(cfg)&&!busOwned&&!allocations&&!devices);failDevice=false;
  failTransfers=1;assert(!leds.configure(cfg)&&!busOwned&&!allocations&&!devices);
  FanIoVirtualLeds taskFailure;taskFailure.begin();failTask=true;
  assert(!taskFailure.configure(cfg)&&!busOwned&&!allocations&&!devices);failTask=false;
  puts("PASS: actual DMA transport/LED service, configuration/off/reconfigure, duplicate frames, failed-transfer retry, failsafe, heap/bus/device/task failure and resource ownership");
}
