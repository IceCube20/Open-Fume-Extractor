#include "OfeDisplayLocate.h"
#include <cassert>
#include <cstdio>

int main(){
  lv_font_t font;
  for(auto size: {std::pair<int,int>{480,320},{800,480},{320,480}}){
    display_w=size.first;display_h=size.second;
    OfeDisplayLocate popup;
    popup.tick(100,"Lokalisierung\nDieses Display wird gesucht.",&font);
    assert(objects.empty());
    popup.publish(true,100);
    assert(objects.empty()); // Transport never calls LVGL.
    popup.tick(100,"Lokalisierung\nDieses Display wird gesucht.",&font);
    assert(popup.active()&&objects.size()==6);
    const int count=allocations;
    for(auto* obj:objects){assert(!(obj->flags&LV_OBJ_FLAG_CLICKABLE));assert(!(obj->flags&LV_OBJ_FLAG_HIDDEN));}
    auto* panel=objects[0];auto* label=objects[5];
    assert(panel->x>=0&&panel->y>=0&&panel->x+panel->w<=display_w&&panel->y+panel->h<=display_h);
    assert(label->text.find("Dieses Display")!=std::string::npos);
    assert(label->x>=0&&label->x+label->w<=panel->w&&label->y+label->h<=panel->h);
    popup.tick(300,"Locating\nThis display is being located.",&font);
    assert(objects[1]->color==0xFFFFFF&&label->text.find("Locating")!=std::string::npos);
    popup.tick(600,"Locating\nThis display is being located.",&font);assert(objects[1]->color==0x0024FF);
    popup.publish(true,7000);popup.tick(7000,"Locating",&font);assert(popup.active());
    popup.tick(15000,"Locating",&font);assert(!popup.active());
    for(auto* obj:objects)assert(obj->flags&LV_OBJ_FLAG_HIDDEN);
    popup.publish(true,15100);popup.tick(15100,"Locating",&font);assert(popup.active()&&allocations==count);
    popup.publish(false,15101);popup.tick(15101,"Locating",&font);assert(!popup.active());
    while(!objects.empty())lv_obj_delete(objects.front());
  }
  for(int fail=0;fail<6;++fail){
    OfeDisplayLocate popup;fail_at=allocations+fail;
    popup.publish(true,100);popup.tick(100,"Locating",&font);assert(objects.empty());
    fail_at=-1;popup.tick(200,"Locating",&font);assert(objects.size()==6);
    while(!objects.empty())lv_obj_delete(objects.front());
  }
  std::puts("PASS: real locate popup: GUI-only creation, sizes/text, alternating border, stop/expiry, no repeated allocations and failure cleanup");
}
