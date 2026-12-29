#pragma once
#include "NodeCliProtocol.h"
#include <Arduino.h>
#include <esp_attr.h>
#include <esp_system.h>
#include <esp_partition.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_idf_version.h>
#include <sdkconfig.h>
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
#include <esp_core_dump.h>
#endif

namespace ofe_node_diag {
constexpr size_t Chunk = 256, MaxDump = 1024U * 1024U;
inline uint32_t crc32(uint32_t crc, const uint8_t* bytes, size_t count) {
  crc = ~crc;
  while (count--) {
    crc ^= *bytes++;
    for (unsigned bit=0;bit<8;++bit) crc=(crc>>1)^(0xEDB88320U & (0U-(crc&1U)));
  }
  return ~crc;
}
inline const char* resetName(esp_reset_reason_t reason) {
  switch(reason) {
    case ESP_RST_POWERON:return "power-on";
    case ESP_RST_SW:return "software";
    case ESP_RST_PANIC:return "panic";
    case ESP_RST_INT_WDT:return "interrupt-watchdog";
    case ESP_RST_TASK_WDT:return "task-watchdog";
    case ESP_RST_WDT:return "other-watchdog";
    case ESP_RST_DEEPSLEEP:return "deep-sleep";
    case ESP_RST_BROWNOUT:return "brownout";
    case ESP_RST_SDIO:return "SDIO";
    default:return "other/unknown";
  }
}
struct RetainedBoots {uint32_t magic, count, inverse;};
static RTC_NOINIT_ATTR RetainedBoots retained_boots;
inline bool handles(const char* command) {
  return !strcmp(command,"resetinfo") || !strcmp(command,"crash") || !strncmp(command,"crash ",6);
}
inline bool readArgs(const char* args,uint32_t& token,uint32_t& offset) {
  char id[9]={},pos[11]={};size_t a=0,b=0;
  while(*args && *args!=' ') {if(a==8)return false;id[a++]=*args++;}
  if(*args++!=' ' || !a)return false;
  while(*args) {if(b==10)return false;pos[b++]=*args++;}
  return b && ofe_node_cli::parseUnsigned(id,UINT32_MAX,token,16) &&
    ofe_node_cli::parseUnsigned(pos,MaxDump,offset);
}
inline void base64(const uint8_t* bytes,size_t count,char* out) {
  static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  size_t used=0;
  for(size_t i=0;i<count;i+=3) {
    const uint32_t v=uint32_t(bytes[i])<<16 | (i+1<count?uint32_t(bytes[i+1])<<8:0) | (i+2<count?bytes[i+2]:0);
    out[used++]=alphabet[(v>>18)&63];out[used++]=alphabet[(v>>12)&63];
    out[used++]=i+1<count?alphabet[(v>>6)&63]:'=';out[used++]=i+2<count?alphabet[v&63]:'=';
  }
  out[used]=0;
}
} // namespace ofe_node_diag

// Immutable after begin(): checksum/summary work happens before bus/UI workers
// start. CLI reads at most 256 flash bytes, never erases or writes the dump.
class OfeNodeDiagnostics {
 public:
  void begin(const char* firmware,uint64_t uid) {
    if(initialized_)return;
    initialized_=true;firmware_=firmware;uid_=uid;reset_=esp_reset_reason();
    auto& boot=ofe_node_diag::retained_boots;
    if(reset_==ESP_RST_POWERON || reset_==ESP_RST_BROWNOUT ||
       boot.magic!=0x4F464542U || boot.inverse!=~boot.count)boot.count=0;
    if(++boot.count==0)boot.count=1;
    boot.magic=0x4F464542U;boot.inverse=~boot.count;boots_=boot.count;
    token_=esp_random();if(!token_)token_=1;
#if CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH
    partition_=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_COREDUMP,nullptr);
    if(!partition_){state_="no-coredump-partition";return;}
    uint32_t header=0;
    error_=esp_partition_read(partition_,0,&header,sizeof(header));
    if(error_!=ESP_OK){state_="read-error";return;}
    if(!header || header==UINT32_MAX){state_="empty";return;}
    size_t address=0,size=0;
    error_=esp_core_dump_image_get(&address,&size);
    if(error_!=ESP_OK || address<partition_->address || size<24 ||
       size>ofe_node_diag::MaxDump || address-partition_->address>partition_->size ||
       size>partition_->size-(address-partition_->address)){state_="invalid-image";return;}
    error_=esp_core_dump_image_check();
    if(error_!=ESP_OK){state_="invalid-checksum";return;}
    offset_=uint32_t(address-partition_->address);
    uint8_t bytes[ofe_node_diag::Chunk];
    for(size_t pos=0;pos<size;pos+=sizeof(bytes)) {
      const size_t count=size-pos<sizeof(bytes)?size-pos:sizeof(bytes);
      error_=esp_partition_read(partition_,offset_+pos,bytes,count);
      if(error_!=ESP_OK){state_="read-error";return;}
      crc_=ofe_node_diag::crc32(crc_,bytes,count);
      if((pos&4095U)==0)delay(1);
    }
    size_=uint32_t(size);state_="ready";
#if CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF
    auto* summary=static_cast<esp_core_dump_summary_t*>(heap_caps_calloc(1,sizeof(esp_core_dump_summary_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    if(summary) {
      if(esp_core_dump_get_summary(summary)==ESP_OK) {
        summary_=true;pc_=summary->exc_pc;
        memcpy(task_,summary->exc_task,sizeof(task_)-1);
        const size_t sha_size=sizeof(summary->app_elf_sha256)<sizeof(elf_sha_)-1?sizeof(summary->app_elf_sha256):sizeof(elf_sha_)-1;
        memcpy(elf_sha_,summary->app_elf_sha256,sha_size);
#if defined(CONFIG_IDF_TARGET_ARCH_XTENSA) || defined(__XTENSA__)
        depth_=uint8_t(summary->exc_bt_info.depth<16?summary->exc_bt_info.depth:16);
        memcpy(backtrace_,summary->exc_bt_info.bt,depth_*sizeof(uint32_t));
        backtrace_corrupt_=summary->exc_bt_info.corrupted;
#endif
      }
      heap_caps_free(summary);
    }
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5,5,0)
    if(esp_core_dump_get_panic_reason(reason_,sizeof(reason_))!=ESP_OK)reason_[0]=0;
#endif
    clean(task_,sizeof(task_));clean(reason_,sizeof(reason_));clean(elf_sha_,sizeof(elf_sha_));
#endif
#else
    state_="SDK-flash-coredump-disabled";
#endif
  }
  bool command(const char* command,char* output,size_t capacity) const {
    if(!ofe_node_diag::handles(command))return false;
    ofe_node_cli::Text text(output,capacity);
    if(!strcmp(command,"resetinfo")) {
      text.add("Reset: %s (%u)\nCurrent FW: %s\nUID: %016llX\nUptime: %lu s\nRTC boot count: %lu (not a lifetime counter; retention depends on reset)\nCrash storage: %s\n",
        ofe_node_diag::resetName(reset_),unsigned(reset_),firmware_,(unsigned long long)uid_,
        (unsigned long)(millis()/1000U),(unsigned long)boots_,state_);
    }else if(!strcmp(command,"crash") || !strcmp(command,"crash info")) {
      text.add("OFECRASH1 size=%lu token=%08lX chunk=%u crc32=%08lX\nStorage: %s error=0x%lX\nCurrent FW: %s UID=%016llX\n",
        (unsigned long)size_,(unsigned long)token_,unsigned(ofe_node_diag::Chunk),(unsigned long)crc_,
        state_,(unsigned long)error_,firmware_,(unsigned long long)uid_);
      if(size_) {
        text.add("Stored crash may be from an older firmware; keep the matching ELF.\n");
        if(summary_)text.add("Crashed task: %s PC=0x%08lX\nCrash ELF SHA-256 (SDK prefix): %s\n",task_,(unsigned long)pc_,elf_sha_);
        if(reason_[0])text.add("Panic: %s\n",reason_);
        if(depth_) {
          text.add("Backtrace%s:",backtrace_corrupt_?" (corrupt)":"");
          for(unsigned i=0;i<depth_;++i)text.add(" 0x%08lX",(unsigned long)backtrace_[i]);
          text.add("\n");
        }
        text.add("Download via MCU CLI: crash download. Contains memory; keep private.\n");
      }else text.add("No downloadable valid core dump. Power loss/hard resets may leave no dump.\n");
    }else if(!strncmp(command,"crash read ",11)) {
      uint32_t token=0,position=0;
      if(!ofe_node_diag::readArgs(command+11,token,position) || token!=token_ || !size_ || position>=size_) {
        text.add("ERROR: stale/invalid crash read; query crash again\n");return true;
      }
      uint8_t bytes[ofe_node_diag::Chunk];
      char encoded[(ofe_node_diag::Chunk+2)/3*4+1];
      const size_t count=size_-position<sizeof(bytes)?size_-position:sizeof(bytes);
      const esp_err_t read_error=esp_partition_read(partition_,offset_+position,bytes,count);
      if(read_error!=ESP_OK){text.add("ERROR: crash read failed 0x%lX\n",(unsigned long)read_error);return true;}
      ofe_node_diag::base64(bytes,count,encoded);
      text.add("OFECHUNK1 token=%08lX offset=%lu count=%u crc32=%08lX\n%s\n",
        (unsigned long)token_,(unsigned long)position,unsigned(count),
        (unsigned long)ofe_node_diag::crc32(0,bytes,count),encoded);
    }else text.add("Use crash | crash info | crash download (MCU web)\n");
    return true;
  }
 private:
  static void clean(char* value,size_t size) {
    value[size-1]=0;
    for(size_t i=0;i<size && value[i];++i)if(uint8_t(value[i])<32 || uint8_t(value[i])>126)value[i]='?';
  }
  const esp_partition_t* partition_=nullptr;
  const char* firmware_="unknown";
  const char* state_="not-initialized";
  esp_reset_reason_t reset_=ESP_RST_UNKNOWN;
  esp_err_t error_=ESP_OK;
  uint64_t uid_=0;
  uint32_t boots_=0,token_=0,size_=0,offset_=0,crc_=0,pc_=0,backtrace_[16]={};
  uint8_t depth_=0;
  bool initialized_=false,summary_=false,backtrace_corrupt_=false;
  char task_[17]={},elf_sha_[65]={},reason_[96]={};
};
