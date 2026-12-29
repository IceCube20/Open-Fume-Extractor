#include <lvgl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#undef assert
#define assert(x) do { if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);} } while(0)
#define UI_FONT_DEFAULT (&lv_font_montserrat_14)
#define UI_FONT_18 (&lv_font_montserrat_18)
#define DISPLAY_MODULE_CAPACITY 32
static lv_color_t ui_theme_color(uint32_t dark,uint32_t){return lv_color_hex(dark);}
static lv_obj_t* lv_small_button(lv_obj_t*,int,int,int,const char*,lv_event_cb_t){abort();}
static lv_obj_t* lv_label(lv_obj_t*,const char*,int,int,lv_color_t,const lv_font_t*,int){abort();}
static void lv_set_text_c(lv_obj_t*,const char*){abort();}
#include "OfeDisplayHomeActivityUi.h"

static unsigned flushes=0;
static uint16_t pixels[64*64]={};
static void flush(lv_display_t* d,const lv_area_t* area,uint8_t* buffer){
  ++flushes;
  for(int y=area->y1;y<=area->y2;++y){
    memcpy(pixels+y*64+area->x1,buffer,(area->x2-area->x1+1)*2);
    buffer+=(area->x2-area->x1+1)*2;
  }
  lv_display_flush_ready(d);
}
int main(){
  lv_init();
  alignas(64) static uint16_t draw[64*64];
  auto* display=lv_display_create(64,64);
  lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(display,draw,nullptr,sizeof(draw),LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(display,flush);
  lv_timer_set_period(lv_display_get_refr_timer(display),33);
  auto* screen=lv_screen_active();
  lv_obj_set_style_bg_color(screen,lv_color_hex(0),0);
  auto* image=lv_image_create(screen);
  ofe_home_activity::prepare_fan(image);
  lv_obj_set_pos(image,20,20);
  lv_obj_set_style_image_recolor(image,lv_color_hex(0xFFFFFF),0);
  ofe_home_activity::Fan motion{};
  motion.image=image;motion.active=true;motion.percent=100;
  ofe_home_activity::animate(motion,true);
  lv_timer_handler();
  unsigned changes=0;int previous=lv_image_get_rotation(image);
  for(unsigned i=0;i<192;++i){
    lv_tick_inc(16);lv_timer_handler();
    const int angle=lv_image_get_rotation(image);
    const int step=(angle-previous+3600)%3600;
    if(step)++changes;
    assert(step<80); // Also checks repeat boundaries; no full-turn jumps.
    previous=angle;
  }
  assert(changes>=185); // Former 33-ms timer only changes on every third call.
  assert(flushes>=55&&flushes<90); // The display refresh period is still 33 ms.
  unsigned ink=0;for(auto pixel:pixels)if(pixel)++ink;
  assert(ink>20); // The original raster actually rendered, not just its angle.
  const int phase=lv_image_get_rotation(image);
  ofe_home_activity::animate(motion,true);
  assert(lv_image_get_rotation(image)==phase);
  motion.percent=80;ofe_home_activity::animate(motion,true);
  assert(lv_image_get_rotation(image)==phase);
  ofe_home_activity::animate(motion,false);
  assert(!motion.running&&lv_image_get_rotation(image)==0);
  const unsigned stopped_flushes=flushes;
  for(unsigned i=0;i<8;++i){lv_tick_inc(16);lv_timer_handler();}
  assert(flushes<=stopped_flushes+1);
  lv_display_delete(display);lv_deinit();
  printf("PASS: actual LVGL fan rotation %u/192 steps, wrap/phase/stop, original pixels visible, panel refresh unchanged\n",changes);
}
