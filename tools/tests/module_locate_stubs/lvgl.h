#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>

enum lv_obj_flag_t { LV_OBJ_FLAG_CLICKABLE=1, LV_OBJ_FLAG_SCROLLABLE=2, LV_OBJ_FLAG_HIDDEN=4 };
struct lv_font_t {};
struct lv_display_t {};
struct lv_obj_t {
  lv_obj_t* parent=nullptr;
  int32_t x=0,y=0,w=0,h=0;
  uint32_t flags=3,color=0;
  std::string text="Text";
};
constexpr int LV_OPA_COVER=255, LV_TEXT_ALIGN_CENTER=1, LV_LABEL_LONG_WRAP=1;
inline int display_w=480,display_h=320,allocations=0,fail_at=-1;
inline lv_obj_t layer;
inline std::vector<lv_obj_t*> objects;
inline lv_display_t* lv_display_get_default(){return nullptr;}
inline int32_t lv_display_get_horizontal_resolution(lv_display_t*){return display_w;}
inline int32_t lv_display_get_vertical_resolution(lv_display_t*){return display_h;}
inline lv_obj_t* lv_layer_top(){return &layer;}
inline lv_obj_t* lv_obj_create(lv_obj_t* parent){
  if(allocations++==fail_at)return nullptr;
  auto* p=new lv_obj_t;p->parent=parent;objects.push_back(p);return p;
}
inline lv_obj_t* lv_label_create(lv_obj_t* p){return lv_obj_create(p);}
inline void lv_obj_delete(lv_obj_t* p){
  auto all=objects;for(auto* child:all)if(child->parent==p)lv_obj_delete(child);
  objects.erase(std::remove(objects.begin(),objects.end(),p),objects.end());delete p;
}
inline void lv_obj_remove_style_all(lv_obj_t*){}
inline void lv_obj_remove_flag(lv_obj_t* p,lv_obj_flag_t f){p->flags&=~uint32_t(f);}
inline void lv_obj_add_flag(lv_obj_t* p,lv_obj_flag_t f){p->flags|=uint32_t(f);}
inline void lv_obj_set_style_bg_opa(lv_obj_t*,int,int){}
inline void lv_obj_set_style_bg_color(lv_obj_t* p,uint32_t color,int){p->color=color;}
inline uint32_t lv_color_hex(uint32_t v){return v;}
inline uint32_t lv_color_white(){return 0xFFFFFF;}
inline void lv_obj_set_style_text_color(lv_obj_t*,uint32_t,int){}
inline void lv_obj_set_style_text_font(lv_obj_t*,const lv_font_t*,int){}
inline void lv_obj_set_style_text_align(lv_obj_t*,int,int){}
inline void lv_obj_set_size(lv_obj_t* p,int32_t w,int32_t h){p->w=w;p->h=h;}
inline void lv_obj_set_pos(lv_obj_t* p,int32_t x,int32_t y){p->x=x;p->y=y;}
inline void lv_obj_set_width(lv_obj_t* p,int32_t w){p->w=w;}
inline void lv_label_set_long_mode(lv_obj_t*,int){}
inline void lv_label_set_text(lv_obj_t* p,const char* text){p->text=text;p->h=44;}
inline const char* lv_label_get_text(lv_obj_t* p){return p->text.c_str();}
inline void lv_obj_center(lv_obj_t* p){p->x=(p->parent->w-p->w)/2;p->y=(p->parent->h-p->h)/2;}
