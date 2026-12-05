#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <vector>
#include "FanIoLedRender.h"
#include "FanIoLedWire.h"
using namespace ofe_fanio;
static void test_scanner_endpoints() {
  LedStripConfig cfg;ledDefaults(cfg);
  cfg.pin=27;cfg.model=1;cfg.count=10;cfg.brightness=25;
  auto& scanner=cfg.channels[0];scanner.enabled=1;scanner.count=4;
  scanner.r=255;scanner.g=0;scanner.b=0;scanner.effect=5;scanner.period_ms=1000;
  auto& next=cfg.channels[1];next.enabled=1;next.first=4;next.r=0;next.g=0;next.b=255;
  uint8_t frame[40]{};
  for(uint32_t offset=0;offset<40;++offset) {
    unsigned seen=0;
    for(uint32_t now=offset;now<1000+offset;now+=40) {
      ledRender(cfg,3,now,frame);
      for(unsigned pixel=0;pixel<4;++pixel)if(frame[pixel*4+1])seen|=1U<<pixel;
      assert(frame[4*4+2]==63); // The next blue zone must remain untouched.
    }
    if(seen!=15)fprintf(stderr,"Scanner offset %u: visited mask 0x%x, expected 0xf\n",offset,seen);
    assert(seen==15);
  }
  puts("PASS: supplied 4-pixel/1000ms scanner reaches every pixel at 25 FPS, all frame offsets, adjacent zone preserved");
}
static void test_new_effects() {
  LedChannelConfig c{};c.count=4;c.period_ms=1000;c.r=255;
  assert(ledScannerHead(1,500,1000)==0);
  for(unsigned count=2;count<=128;++count) {
    std::vector<bool> seen(count,false);
    for(uint32_t phase=0;phase<10000;++phase){const auto head=ledScannerHead(count,phase,10000);assert(head<count);seen[head]=true;}
    for(bool visited:seen)assert(visited);
  }
  c.effect=8;
  assert(ledPixel(c,3,0,0,100).r==255&&ledPixel(c,0,0,0,100).r==0);
  assert(ledPixel(c,0,750,0,100).r==255&&ledPixel(c,3,750,0,100).r==0);
  c.effect=9;
  assert(ledPixel(c,0,0,0,100).r==255&&ledPixel(c,3,0,0,100).r==255);
  assert(ledPixel(c,1,200,0,100).r==255&&ledPixel(c,2,200,0,100).r==255);
  c.effect=10;
  for(unsigned pixel=0;pixel<4;++pixel){assert(ledPixel(c,pixel,0,0,100).r==0);assert(ledPixel(c,pixel,500,0,100).r==255);}
  assert(ledPixel(c,0,250,0,100).r==255&&ledPixel(c,2,250,0,100).r==0);
  c.effect=11;
  assert(ledPixel(c,0,0,0,100).r==0&&ledPixel(c,2,0,0,100).r==255);
  assert(ledPixel(c,0,500,0,100).r==255&&ledPixel(c,2,500,0,100).r==0);
  for(uint8_t effect=8;effect<=11;++effect){c.effect=effect;c.count=1;for(uint32_t now: {0U,40U,500U,999U,0xFFFFFFFFU})(void)ledPixel(c,0,now,1,25);}
  puts("PASS: scanner head bounds/reachability 1..128, reverse chase, mirrored scanner, empty/full wipe, moving wave and single-pixel zones");
}
int main() {
  test_scanner_endpoints();
  test_new_effects();
  {
    LedStripConfig dim;ledDefaults(dim);dim.pin=27;dim.count=2;dim.model=1;dim.brightness=25;
    auto& a=dim.channels[0];a.enabled=1;a.r=a.g=a.b=255;
    auto& b=dim.channels[1];b.enabled=1;b.first=1;b.r=255;b.g=b.b=0;
    dim.channel_brightness[0]=50;uint8_t pixels[8]{};
    ledRender(dim,3,500,pixels);assert(pixels[3]==31&&pixels[5]==63);
    dim.channel_brightness[0]=0;ledRender(dim,3,500,pixels);assert(pixels[3]==0&&pixels[5]==63);
    dim.brightness=1;dim.channel_brightness[0]=50;ledRender(dim,3,500,pixels);assert(pixels[3]==1);
    dim.brightness=0;ledRender(dim,3,500,pixels);for(auto value:pixels)assert(!value);
    for(uint8_t effect=0;effect<=LED_EFFECT_MAX;++effect){
      a.effect=effect;
      for(uint32_t now: {0U,40U,500U,999U,0xFFFFFFFFU}){
        const auto old=ledPixel(a,0,now,1,25),full=ledPixel(a,0,now,1,25,100),off=ledPixel(a,0,now,1,25,0);
        assert(!memcmp(&old,&full,sizeof(old)));assert(!off.r&&!off.g&&!off.b&&!off.w);
      }
    }
    puts("PASS: per-channel 0/50/100 percent, global cap, adjacent zones, low-level precision and all effects");
  }
  LedColor c=ledAutoWhite({255,255,255,0},true);
  assert(c.r==0&&c.g==0&&c.b==0&&c.w==255);
  c=ledAutoWhite({128,64,64,0},true);
  assert(c.r==64&&!c.g&&!c.b&&c.w==64);
  c=ledAutoWhite({0,0,0,180},false);
  assert(c.r==180&&c.g==180&&c.b==180&&!c.w);
  LedStripConfig cfg;ledDefaults(cfg);cfg.pin=23;cfg.count=128;cfg.brightness=100;
  auto& zone=cfg.channels[0];zone.enabled=1;zone.count=128;zone.r=0;zone.g=0;zone.b=255;
  for(uint8_t model=0;model<4;++model) {
    cfg.model=model;
    for(uint8_t effect=0;effect<=LED_EFFECT_MAX;++effect) {
      zone.effect=effect;assert(ledValidate(cfg));
      std::vector<uint8_t> guarded(ledFrameBytes(cfg)+2,0xA5);
      for(uint32_t now: {0U,1U,499U,500U,999U,1000U,0xFFFFFFF0U,0xFFFFFFFFU}) {
        ledRender(cfg,1,now,guarded.data()+1);
        assert(guarded.front()==0xA5&&guarded.back()==0xA5);
        if(effect!=6) {
          const uint8_t stride=ledRgbw(model)?4:3;
          for(size_t pixel=0;pixel<128;++pixel) {
            const auto* p=guarded.data()+1+pixel*stride;
            assert(p[0]==0&&p[1]==0);
            if(stride==4)assert(p[3]==0); // No unsolicited white during blue effects.
          }
        }
      }
      ledRender(cfg,0,123,guarded.data()+1);
      for(size_t i=1;i+1<guarded.size();++i)assert(guarded[i]==0);
    }
  }
  zone.effect=0;zone.r=11;zone.g=22;zone.b=33;
  uint8_t frame[512]{};
  cfg.model=0;ledRender(cfg,1,0,frame);assert(frame[0]==22&&frame[1]==11&&frame[2]==33);
  cfg.model=2;ledRender(cfg,1,0,frame);assert(frame[0]==11&&frame[1]==22&&frame[2]==33);
  cfg.model=1;ledRender(cfg,1,0,frame);assert(frame[0]==11&&frame[1]==0&&frame[2]==22&&frame[3]==11);
  cfg.model=3;ledRender(cfg,1,0,frame);assert(frame[0]==0&&frame[1]==11&&frame[2]==22&&frame[3]==11);
  auto& overlap=cfg.channels[31];overlap.enabled=1;overlap.first=1;overlap.count=1;
  overlap.r=255;overlap.g=0;overlap.b=0;
  ledRender(cfg,0x80000001U,0,frame);assert(frame[4]==255&&!frame[5]&&!frame[6]&&!frame[7]);
  overlap.effect=LED_EFFECT_MAX+1;assert(!ledValidate(cfg));overlap.enabled=0;overlap.effect=0;
  // Verify every possible color byte, bit order, per-chip high/low timing and reset guards.
  for(bool rgbw: {false,true})for(unsigned value=0;value<256;++value) {
    const uint8_t data=uint8_t(value);
    std::vector<uint8_t> wire(ledWireBytes(1)+1,0xA5);
    assert(!ledEncodeWire(&data,1,rgbw,wire.data(),ledWireBytes(1)-1));
    assert(ledEncodeWire(&data,1,rgbw,wire.data(),ledWireBytes(1)));
    assert(wire.back()==0xA5);
    for(size_t i=0;i<LED_RESET_BYTES;++i)assert(wire[i]==0);
    for(unsigned bit=0;bit<8;++bit) {
      const unsigned high=(value&(0x80>>bit))?(rgbw?5:6):(rgbw?2:3);
      for(unsigned tick=0;tick<10;++tick) {
        const size_t offset=LED_RESET_BYTES*8+bit*10+tick;
        assert(bool(wire[offset/8]&(0x80>>(offset%8)))==(tick<high));
      }
    }
    for(size_t i=LED_RESET_BYTES+10;i<ledWireBytes(1);++i)assert(wire[i]==0);
  }
  std::vector<uint8_t> wire(ledWireBytes(512)+1,0xA5);
  memset(frame,0xFF,sizeof(frame));
  assert(ledEncodeWire(frame,sizeof(frame),true,wire.data(),wire.size()-1)&&wire.back()==0xA5);
  puts("PASS: automatic RGBW, legacy white on RGB, all color orders/effects, overlap/off/rollover, every wire byte, chip timings, reset guards and 128-pixel bounds");
}
