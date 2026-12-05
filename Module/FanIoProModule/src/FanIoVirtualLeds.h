#pragma once
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include "FanIoLedTransport.h"

class FanIoVirtualLeds {
public:
  void begin() { core_=xPortGetCoreID(); mutex_=xSemaphoreCreateMutex(); }
  uint32_t mask() const { return mask_.load(); }
  void setMask(uint32_t value) { mask_.store(value); }
  void setChannel(uint8_t index,bool on) {
    if(index>=32)return;
    const uint32_t bit=uint32_t(1)<<index;
    if(on)mask_.fetch_or(bit);else mask_.fetch_and(~bit);
  }
  void allow(bool value) { allowed_.store(value); if(!value)mask_.store(0); }
  void stop() {
    if(!mutex_)return;
    xSemaphoreTake(mutex_,portMAX_DELAY);
    stopLocked();
    xSemaphoreGive(mutex_);
  }
  bool configure(const ofe_fanio::LedStripConfig& cfg) {
    if(!ofe_fanio::ledValidate(cfg)||!mutex_)return false;
    xSemaphoreTake(mutex_,portMAX_DELAY);
    stopLocked();
    if(cfg.pin==0xFF){xSemaphoreGive(mutex_);return true;}
    if(!transport_.begin(cfg)){xSemaphoreGive(mutex_);return false;}
    config_=cfg;
    if(!task_&&xTaskCreatePinnedToCore(taskEntry,"fanioLED",4096,this,1,&task_,core_)!=pdPASS) {
      transport_.end(); task_=nullptr; xSemaphoreGive(mutex_); return false;
    }
    memset(frame_,0,sizeof(frame_));
    if(!transport_.show(frame_,ofe_fanio::ledFrameBytes(cfg),ofe_fanio::ledRgbw(cfg.model))) {
      transport_.end();xSemaphoreGive(mutex_);return false;
    }
    configured_=true;dirty_=true;
    xSemaphoreGive(mutex_);
    return true;
  }
private:
  void stopLocked() {
    mask_.store(0);
    if(configured_) {
      memset(frame_,0,sizeof(frame_));
      transport_.show(frame_,ofe_fanio::ledFrameBytes(config_),ofe_fanio::ledRgbw(config_.model));
    }
    configured_=false;transport_.end();
  }
  static void taskEntry(void* p) {
    for(;;) {
      static_cast<FanIoVirtualLeds*>(p)->tick();
      vTaskDelay(pdMS_TO_TICKS(40) ? pdMS_TO_TICKS(40) : 1);
    }
  }
  void tick() {
    if(xSemaphoreTake(mutex_,0)!=pdTRUE)return;
    if(configured_) {
      const uint32_t active=allowed_.load()?mask_.load():0;
      ofe_fanio::ledRender(config_,active,millis(),frame_);
      const uint16_t bytes=ofe_fanio::ledFrameBytes(config_);
      if(dirty_||memcmp(frame_,last_frame_,bytes)!=0) {
        if(transport_.show(frame_,bytes,ofe_fanio::ledRgbw(config_.model))) {
          memcpy(last_frame_,frame_,bytes);dirty_=false;
        } else {
          dirty_=true;
          if(uint32_t(millis()-last_error_ms_)>=5000) {
            log_e("LED frame transfer failed");last_error_ms_=millis();
          }
        }
      }
    }
    xSemaphoreGive(mutex_);
  }
  SemaphoreHandle_t mutex_=nullptr;
  TaskHandle_t task_=nullptr;
  BaseType_t core_=1;
  FanIoLedTransport transport_;
  ofe_fanio::LedStripConfig config_{};
  std::atomic<uint32_t> mask_{0};
  std::atomic<bool> allowed_{false};
  uint8_t frame_[ofe_fanio::LED_PIXELS_MAX*4]{};
  uint8_t last_frame_[ofe_fanio::LED_PIXELS_MAX*4]{};
  uint32_t last_error_ms_=0;
  bool configured_=false,dirty_=true;
};
