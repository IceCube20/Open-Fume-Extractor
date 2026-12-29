#include "NodeDiagnostics.h"
#include "NodeFaults.h"
#include <cassert>
#include <cstdlib>
#include <vector>
#include <string>
#include <algorithm>
static std::vector<uint8_t> image;
static esp_partition_t partition{0x3F0000,65536};
static bool partition_exists=true,valid=true,summary_available=true;
static unsigned reads=0,allocations=0,nonce=0x12345000;
static esp_reset_reason_t reset_reason=ESP_RST_POWERON;
uint32_t millis(){return 123000;}
void delay(unsigned long){}
esp_reset_reason_t esp_reset_reason(){return reset_reason;}
uint32_t esp_random(){return ++nonce;}
const esp_partition_t* esp_partition_find_first(int,int,const char*){return partition_exists?&partition:nullptr;}
esp_err_t esp_partition_read(const esp_partition_t* part,size_t offset,void* out,size_t count){
 assert(part==&partition);++reads;
 if(offset>image.size()||count>image.size()-offset)return ESP_FAIL;
 memcpy(out,image.data()+offset,count);return ESP_OK;
}
void* heap_caps_calloc(size_t n,size_t size,unsigned){++allocations;return calloc(n,size);}
void heap_caps_free(void* value){free(value);}
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
esp_err_t esp_core_dump_image_get(size_t* address,size_t* size){*address=partition.address;*size=image.size();return ESP_OK;}
esp_err_t esp_core_dump_image_check(){return valid?ESP_OK:ESP_ERR_INVALID_CRC;}
esp_err_t esp_core_dump_get_summary(esp_core_dump_summary_t* summary){
 if(!summary_available)return ESP_FAIL;
 memcpy(summary->exc_task,"rs485_worker",13);summary->exc_pc=0x40012345;
 snprintf(reinterpret_cast<char*>(summary->app_elf_sha256),sizeof(summary->app_elf_sha256),"%s","old-firmware-elf-hash");
#ifndef TEST_RISCV
 summary->exc_bt_info.depth=2;summary->exc_bt_info.bt[0]=0x40012345;summary->exc_bt_info.bt[1]=0x40056789;
#endif
 return ESP_OK;
}
esp_err_t esp_core_dump_get_panic_reason(char* out,size_t count){snprintf(out,count,"Interrupt wdt timeout");return ESP_OK;}
#endif
static std::vector<uint8_t> unbase64(const char* encoded){
 static const std::string alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
 std::vector<uint8_t> result;uint32_t value=0;unsigned bits=0;
 for(;*encoded&&*encoded!='\n'&&*encoded!='=';++encoded){
  const size_t index=alphabet.find(*encoded);assert(index!=std::string::npos);
  value=(value<<6)|unsigned(index);bits+=6;
  if(bits>=8){bits-=8;result.push_back(uint8_t(value>>bits));}
 }
 return result;
}
int main(){
 assert(ofe_node_diag::crc32(0,reinterpret_cast<const uint8_t*>("123456789"),9)==0xCBF43926U);
 char out[1024];uint32_t token=0,offset=0;
 for(const char* bad:{"","123456789 0","12345678","12345678 -1","12345678 1 2","ZZ 0","12345678 1048577"})
   assert(!ofe_node_diag::readArgs(bad,token,offset));
 assert(ofe_node_diag::readArgs("12345678 0",token,offset)&&token==0x12345678&&offset==0);
 image.assign(4,255);
 OfeNodeDiagnostics empty;empty.begin("new-fw",123);assert(empty.command("resetinfo",out,sizeof(out)));
 assert(strstr(out,"power-on")&&strstr(out,"new-fw")&&strstr(out,"RTC boot count: 1"));
 assert(!empty.command("not-a-command",out,sizeof(out)));
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
 assert(empty.command("crash",out,sizeof(out))&&strstr(out,"size=0")&&strstr(out,"empty"));
 partition_exists=false;OfeNodeDiagnostics missing;missing.begin("new-fw",123);missing.command("crash",out,sizeof(out));
 assert(strstr(out,"no-coredump-partition"));partition_exists=true;
 image.resize(2701);for(size_t i=0;i<image.size();++i)image[i]=uint8_t(i*17+3);
 const uint32_t length=uint32_t(image.size());memcpy(image.data(),&length,4);
 valid=false;OfeNodeDiagnostics corrupt;corrupt.begin("new-fw",123);corrupt.command("crash",out,sizeof(out));
 assert(strstr(out,"invalid-checksum")&&strstr(out,"size=0"));valid=true;
 reset_reason=ESP_RST_PANIC;
 OfeNodeDiagnostics good;good.begin("new-fw",0x12345678);good.command("crash",out,sizeof(out));
 assert(strstr(out,"Crashed task: rs485_worker")&&strstr(out,"old-firmw")&&strstr(out,"SDK prefix")&&strstr(out,"Interrupt wdt timeout"));
 unsigned size,chunk;unsigned long manifest_token,checksum;
 assert(sscanf(out,"OFECRASH1 size=%u token=%lx chunk=%u crc32=%lx",&size,&manifest_token,&chunk,&checksum)==4);
 assert(size==image.size()&&chunk==256);
 const unsigned reads_before=reads,allocs_before=allocations;
 good.command("crash",out,sizeof(out));good.command("resetinfo",out,sizeof(out));good.begin("ignored",0);
 assert(reads==reads_before&&allocations==allocs_before);
 std::vector<uint8_t> joined;
 for(size_t pos=0;pos<image.size();pos+=256){
  char command[64];snprintf(command,sizeof(command),"crash read %08lx %u",manifest_token,unsigned(pos));
  assert(good.command(command,out,sizeof(out)));
  unsigned long reply_token,reply_crc;unsigned reply_pos,count;
  assert(sscanf(out,"OFECHUNK1 token=%lx offset=%u count=%u crc32=%lx",&reply_token,&reply_pos,&count,&reply_crc)==4);
  assert(reply_token==manifest_token&&reply_pos==pos&&count<=256&&strlen(out)<1023);
  const auto part=unbase64(strchr(out,'\n')+1);
  assert(part.size()==count&&ofe_node_diag::crc32(0,part.data(),part.size())==reply_crc);
  joined.insert(joined.end(),part.begin(),part.end());
 }
 assert(joined==image&&ofe_node_diag::crc32(0,joined.data(),joined.size())==checksum);
 good.command("crash read 00000000 0",out,sizeof(out));assert(strstr(out,"ERROR"));
 char last[64];snprintf(last,sizeof(last),"crash read %08lx %u",manifest_token,size);
 good.command(last,out,sizeof(out));assert(strstr(out,"ERROR"));
#else
 empty.command("crash",out,sizeof(out));assert(strstr(out,"SDK-flash-coredump-disabled")&&strstr(out,"size=0"));
#endif
 {
  ofe_node_cli::Text text(out,sizeof(out));ofe_node_faults::output(text,7,0x0801);
  assert(strstr(out,"Local device bus inactive")&&strstr(out,"Repeated response timeouts")&&!strstr(out,"No speed feedback"));
 }
 {
  ofe_node_cli::Text text(out,sizeof(out));ofe_node_faults::output(text,1,0x0041);
  assert(strstr(out,"Filter lifetime expired")&&strstr(out,"Blower damaged"));
 }
 {
  ofe_node_cli::Text text(out,sizeof(out));ofe_node_faults::output(text,3,0x8500);
  assert(strstr(out,"No speed feedback")&&strstr(out,"RPM below")&&strstr(out,"Unknown/reserved"));
 }
 puts("PASS: actual node diagnostics; reset/counter, empty/missing/corrupt dump, retained summary, immutable metadata, bounded export, base64/CRC, stale/range rejection, architecture guards and fault decoding");
}
