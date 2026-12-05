#pragma once
#include "FanIoLedConfig.h"

namespace ofe_fanio {
struct LedColor { uint8_t r, g, b, w; };
inline bool ledRgbw(uint8_t model) { return model == 1 || model == 3; }
inline uint8_t ledAdd(uint8_t a, uint8_t b) {
  const uint16_t sum = uint16_t(a) + b;
  return sum > 255 ? 255 : uint8_t(sum);
}
inline LedColor ledAutoWhite(LedColor c, bool rgbw) {
  // Preserve legacy W-only configurations even after switching to an RGB strip.
  c.r = ledAdd(c.r, c.w); c.g = ledAdd(c.g, c.w); c.b = ledAdd(c.b, c.w);
  c.w = 0;
  if (rgbw) {
    uint8_t common = c.r < c.g ? c.r : c.g;
    if (c.b < common) common = c.b;
    c.r -= common; c.g -= common; c.b -= common; c.w = common;
  }
  return c;
}
inline LedColor ledWheel(uint8_t position) {
  if (position < 85) return {uint8_t(255-position*3), uint8_t(position*3), 0, 0};
  if (position < 170) { position -= 85; return {0, uint8_t(255-position*3), uint8_t(position*3), 0}; }
  position -= 170; return {uint8_t(position*3), 0, uint8_t(255-position*3), 0};
}
inline uint8_t ledTriangle(uint32_t phase, uint32_t width) {
  if (!width || phase >= width) return 0;
  const uint32_t half = width/2;
  return uint8_t(phase < half ? phase*255/(half ? half : 1) : (width-phase)*255/(width-half));
}
inline uint32_t ledScannerHead(uint32_t count, uint32_t phase, uint32_t period) {
  if (count < 2 || !period) return 0;
  // Each endpoint gets a full discrete step instead of only the exact turn instant.
  const uint32_t steps = 2*(count-1);
  const uint32_t step = phase*steps/period;
  return step < count ? step : steps-step;
}
inline LedColor ledPixel(const LedChannelConfig& c, uint16_t index, uint32_t now,
                         uint8_t model, uint8_t brightness, uint8_t channel_brightness = 100) {
  LedColor color{c.r,c.g,c.b,c.w};
  uint32_t level = 255;
  const uint32_t period = c.period_ms ? c.period_ms : 1000;
  const uint32_t phase = now % period;
  if (c.effect <= 2) level = ledLevel(c, now);
  else if (c.effect == 3) {
    const uint32_t pulse = period/6;
    level = ledTriangle(phase, pulse);
    if (phase >= period/4) {
      const uint32_t second = ledTriangle(phase-period/4, pulse)*3/4;
      if (second > level) level = second;
    }
  } else if (c.effect == 4 || c.effect == 5 || c.effect == 8 || c.effect == 9) {
    const uint32_t count = c.count ? c.count : 1;
    const bool chase = c.effect == 4 || c.effect == 8;
    const uint32_t head = chase ? (c.effect == 8 ? count-1-phase*count/period : phase*count/period) :
      ledScannerHead(count,phase,period);
    uint32_t distance = chase ? (c.effect == 8 ? (index+count-head)%count : (head+count-index)%count) :
      (head > index ? head-index : index-head);
    if (c.effect == 9) {
      const uint32_t opposite = count-1-head;
      const uint32_t other = opposite > index ? opposite-index : index-opposite;
      if (other < distance) distance = other;
    }
    const uint32_t tail = count/4 > 1 ? count/4 : 1;
    level = distance < tail ? 255-distance*255/tail : 0;
  } else if (c.effect == 6) {
    color = ledWheel(uint8_t(phase*256/period + uint32_t(index)*256/(c.count ? c.count : 1)));
  } else if (c.effect == 7) {
    // Pixel-local phase offsets: no random whole-strip flashes or white injection.
    const uint32_t seed = (uint32_t(index)+1)*2654435761UL;
    const uint32_t local = (phase + seed%period)%period;
    level = 12 + uint32_t(ledTriangle(local, period/3))*243/255;
  } else if (c.effect == 10) {
    const uint32_t count = c.count ? c.count : 1;
    const uint32_t step = phase*2*count/period;
    const uint32_t lit = step <= count ? step : 2*count-step;
    level = index < lit ? 255 : 0;
  } else if (c.effect == 11) {
    const uint32_t count = c.count ? c.count : 1;
    level = ledTriangle((phase+uint32_t(index)*period/count)%period,period);
  }
  color = ledAutoWhite(color, ledRgbw(model));
  const uint32_t scale = level*brightness*channel_brightness;
  color.r = uint32_t(color.r)*scale/2550000;
  color.g = uint32_t(color.g)*scale/2550000;
  color.b = uint32_t(color.b)*scale/2550000;
  color.w = uint32_t(color.w)*scale/2550000;
  return color;
}
inline uint16_t ledFrameBytes(const LedStripConfig& cfg) {
  return cfg.count*(ledRgbw(cfg.model) ? 4 : 3);
}
inline void ledRender(const LedStripConfig& cfg, uint32_t active, uint32_t now, uint8_t* frame) {
  const uint8_t stride = ledRgbw(cfg.model) ? 4 : 3;
  memset(frame, 0, ledFrameBytes(cfg));
  for (uint8_t i=0; i<LED_CHANNELS; ++i) {
    const auto& c = cfg.channels[i];
    if (!c.enabled || !(active & (uint32_t(1)<<i))) continue;
    for (uint16_t p=0; p<c.count && uint32_t(c.first)+p<cfg.count; ++p) {
      const LedColor color = ledPixel(c,p,now,cfg.model,cfg.brightness,cfg.channel_brightness[i]);
      uint8_t* out = frame+(c.first+p)*stride;
      // Higher channel numbers overwrite lower channels, including dark effect pixels.
      out[0] = cfg.model < 2 ? color.g : color.r;
      out[1] = cfg.model < 2 ? color.r : color.g;
      out[2] = color.b;
      if (stride == 4) out[3] = color.w;
    }
  }
}
}
