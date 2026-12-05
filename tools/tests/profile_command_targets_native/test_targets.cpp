#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#define bit(b) (1UL << (b))
#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/ProfileCommandTargets.h"
constexpr uint8_t CMD_ENTITY_GET=0x71,STATUS_OK=0,MODULE_FAN_IO=2,MODULE_FAN_IO_PRO=3,
  MODULE_UNIVERSAL_RS232=7,MODULE_MODBUS_RTU=8;
struct ProfileEntity {bool used=true,command_shadow_valid=false,bool_value=false;uint8_t id=20;const char* type="switch";const char* access="wo";};
ProfileEntity profile_entities[32];uint8_t profile_entity_count=0;
bool str_eq_ci(const char* a,const char* b){return !strcmp(a,b);}
bool profile_entity_readable(const ProfileEntity& e){return !strcmp(e.access,"ro")||!strcmp(e.access,"rw");}
bool profile_entity_writable(const ProfileEntity& e){return !strcmp(e.access,"wo")||!strcmp(e.access,"rw");}
bool can_append_entity(uint8_t o,uint8_t size){return unsigned(o)+4+size<=188;}
uint16_t get_u16_le(const uint8_t* p){return p[0]|uint16_t(p[1])<<8;}
uint32_t get_u32_le(const uint8_t* p){return p[0]|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
void put_u16_le(uint8_t* p,uint16_t n){p[0]=uint8_t(n);p[1]=uint8_t(n>>8);}
void put_u32_le(uint8_t* p,uint32_t n){for(int i=0;i<4;++i)p[i]=uint8_t(n>>(8*i));}
struct Frame {uint8_t cmd=CMD_ENTITY_GET|0x80,len=0,payload[192]{};};
struct Entry {uint8_t id=0,len=0,data[32]{};uint16_t age_ms=0;};
struct ModuleRecord {static constexpr uint8_t UNIVERSAL_ENTITY_MAX=64;uint8_t type=7,universal_entity_count=0;Entry universal_entities[64];ofe_profile_targets::State universal_command_targets;};
Entry* find_universal_entity_state(ModuleRecord& r,uint8_t id){for(uint8_t i=0;i<r.universal_entity_count;++i)if(r.universal_entities[i].id==id)return &r.universal_entities[i];return nullptr;}
uint8_t universal_cached_debug_count(ModuleRecord&){return 0;}
void remember_universal_entity_state(ModuleRecord& r,uint8_t id,const uint8_t* data,uint8_t len){auto* e=find_universal_entity_state(r,id);if(!e){assert(r.universal_entity_count<64);e=&r.universal_entities[r.universal_entity_count++];e->id=id;}e->len=len;memcpy(e->data,data,len);}
#include "generated_targets.inc.h"
int main(){
  uint8_t bytes[192]{};uint8_t o=2;
  assert(append_profile_command_targets(bytes,o)&&o==14&&bytes[2]==98&&bytes[3]==8);
  assert(!get_u32_le(bytes+6)&&!get_u32_le(bytes+10));
  profile_entity_count=7;
  profile_entities[0]={true,true,true,20,"switch","wo"};
  profile_entities[1]={true,true,false,21,"switch","wo"};
  profile_entities[2]={true,true,true,51,"switch","wo"};
  profile_entities[3]={true,true,true,22,"switch","rw"};
  profile_entities[4]={true,true,true,23,"switch","ro"};
  profile_entities[5]={true,false,true,24,"switch","wo"};
  profile_entities[6]={true,true,true,25,"button","wo"};
  o=2;assert(append_profile_command_targets(bytes,o));
  assert(get_u32_le(bytes+6)==0x80000003U&&get_u32_le(bytes+10)==0x80000001U);
  uint8_t full=177;assert(!append_profile_command_targets(bytes,full)&&full==177);
  assert(ofe_profile_targets::entityMask(19)==0&&ofe_profile_targets::entityMask(52)==0);
  for(uint8_t type:{uint8_t(7),uint8_t(8)}){
    Frame f;f.len=14;memcpy(f.payload,bytes,14);f.payload[0]=STATUS_OK;f.payload[1]=1;
    ModuleRecord rec;rec.type=type;uint8_t seen[32]{};
    assert(universal_merge_entity_response(rec,f,32,seen));
    assert(rec.universal_command_targets.supported&&rec.universal_command_targets.known==0x80000003U);
    assert(rec.universal_command_targets.on==0x80000001U&&!rec.universal_entity_count);
    for(auto value:seen)assert(!value); // Not an actual readback or a missing profile entity.
    f.payload[10]=0;f.payload[13]=0;assert(universal_merge_entity_response(rec,f,32,nullptr));
    assert(!rec.universal_command_targets.on);
    f.payload[3]=7;assert(!universal_merge_entity_response(rec,f,32,nullptr));
    f.payload[3]=8;f.payload[1]=2;f.len=19;
    f.payload[14]=22;f.payload[15]=1;f.payload[16]=9;f.payload[17]=0;f.payload[18]=1;
    assert(universal_merge_entity_response(rec,f,32,seen));
    assert(rec.universal_entity_count==1&&rec.universal_entities[0].id==22);
    assert(rec.universal_entities[0].data[0]==1&&rec.universal_entities[0].age_ms==9);
    assert((seen[22>>3]&(1U<<(22&7)))!=0);
    rec.universal_command_targets.reset();assert(!rec.universal_command_targets.supported&&!rec.universal_command_targets.known);
  }
  puts("PASS: actual WO target encoder/decoder, unknown/off/on, bit31, no RO/RW/button readback leakage, frame bounds, type/length guards and reset");
}
