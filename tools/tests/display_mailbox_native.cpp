#include <cassert>
#include <atomic>
#include <cstdint>
#include <iostream>
#include <thread>
#include "OfeDisplayEventMailbox.h"

static OfeDisplayEventMailbox display_events;
struct Frame {uint8_t dst=0,src=0,seq=0,cmd=0,len=0,payload[192]{};};
constexpr uint8_t module_addr=0x40, STATUS_OK=0, CMD_DISPLAY_EVENT=0x55;
using Status=uint8_t;
static uint8_t display_brightness_pct=73,display_language=1,display_theme=0,screensaver_timeout_min=5;
static struct Backlight {
  uint8_t mode() const {return 2;}
  uint8_t minutes() const {return 10;}
} display_backlight;
static void put_u16_le(uint8_t* p, uint16_t n) {p[0]=uint8_t(n);p[1]=uint8_t(n>>8);}
struct Bus {
  Frame last;
  bool inject=false;
  void send(const Frame& f) {
    last=f;
    if(inject) {display_events.publish(28,-1234);inject=false;}
  }
} bus;
#include "display_event.inc.h"

int main() {
  Frame query;query.src=1;query.seq=19;query.cmd=0x23;
  for (uint8_t code=0;code<8;++code) {
    send_status_response(query,code);
    assert(bus.last.dst==1&&bus.last.src==module_addr&&bus.last.seq==19);
    assert(bus.last.cmd==0xa3&&bus.last.len==1&&bus.last.payload[0]==code);
    send_display_settings_response(query,code);
    assert(bus.last.dst==1&&bus.last.src==module_addr&&bus.last.seq==19);
    assert(bus.last.cmd==0xa3&&bus.last.len==7&&bus.last.payload[0]==code);
    assert(bus.last.payload[1]==73&&bus.last.payload[2]==1&&bus.last.payload[3]==0);
    assert(bus.last.payload[4]==5&&bus.last.payload[5]==2&&bus.last.payload[6]==10);
  }
  auto empty=display_events.take();assert(!empty.type&&!empty.value);
  for (int n=-32768;n<=32767;++n) {
    display_events.publish(27,int16_t(n));auto e=display_events.take();
    assert(e.type==27&&e.value==n);
  }
  display_events.publish(1,5);display_events.publish(2,6);
  auto newest=display_events.take();assert(newest.type==2&&newest.value==6);
  display_events.publish(3,7);display_events.clear();assert(!display_events.take().type);
  display_events.publish(27,32767);bus.inject=true;
  Frame req;req.src=1;req.seq=7;handle_display_event(req);
  assert(bus.last.payload[1]==27&&bus.last.payload[2]==255&&bus.last.payload[3]==127);
  assert(bus.last.dst==1&&bus.last.seq==7&&bus.last.len==4);
  handle_display_event(req);
  assert(bus.last.payload[1]==28&&bus.last.payload[2]==46&&bus.last.payload[3]==251);
  handle_display_event(req);assert(!bus.last.payload[1]);
  // Two producers and one consumer: every observed type/value pair must match.
  std::atomic<unsigned> finished{0};
  auto producer=[&](uint8_t type,int16_t value) {
    for(unsigned i=0;i<200000;++i) display_events.publish(type,value);
    ++finished;
  };
  std::thread a(producer,1,-12345),b(producer,2,23456);
  while(finished.load()!=2) {
    const auto e=display_events.take();
    assert((!e.type&&!e.value)||(e.type==1&&e.value==-12345)||(e.type==2&&e.value==23456));
  }
  a.join();b.join();
  std::cout<<"PASS: actual ACK/settings/event responses, in-send publication, signed values, latest-wins, clear and concurrent pairing\n";
}
