#pragma once
#include "esp_system.h"
#include <cstdint>
#include <cstddef>
struct esp_core_dump_summary_t {
  uint32_t exc_tcb;
  char exc_task[16];
  uint32_t exc_pc;
#ifdef TEST_RISCV
  struct {uint8_t stackdump[1024];uint32_t dump_size;}exc_bt_info;
#else
  struct {uint32_t bt[16],depth;bool corrupted;}exc_bt_info;
#endif
  uint32_t core_dump_version;
  uint8_t app_elf_sha256[10];
};
esp_err_t esp_core_dump_image_get(size_t*,size_t*);
esp_err_t esp_core_dump_image_check();
esp_err_t esp_core_dump_get_summary(esp_core_dump_summary_t*);
esp_err_t esp_core_dump_get_panic_reason(char*,size_t);
