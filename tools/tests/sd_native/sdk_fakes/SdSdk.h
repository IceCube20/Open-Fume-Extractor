#pragma once
#include <stdint.h>
#include <stddef.h>
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_INVALID_ARG = 0x102,
  ESP_ERR_INVALID_STATE = 0x103, ESP_ERR_NO_MEM = 0x101, ESP_ERR_TIMEOUT = 0x107;
const char* esp_err_to_name(esp_err_t);
struct FakeSerial { void printf(const char*, ...); };
extern FakeSerial Serial;
using gpio_num_t = int;
constexpr int GPIO_NUM_45 = 45, GPIO_MODE_OUTPUT = 2;
constexpr int SDMMC_HOST_SLOT_0 = 0, SDMMC_SLOT_NO_CD = -1, SDMMC_SLOT_NO_WP = -1;
constexpr uint32_t SDMMC_HOST_FLAG_4BIT = 2, SDMMC_HOST_FLAG_DEINIT_ARG = 32;
struct sdmmc_host_state_t { bool host_initialized; int num_of_init_slots; };
struct sdmmc_host_t {
  uint32_t flags;
  int slot, max_freq_khz;
  float io_voltage;
  esp_err_t (*init)();
  union { esp_err_t (*deinit)(); esp_err_t (*deinit_p)(int); };
  int command_timeout_ms;
};
esp_err_t sdmmc_host_init();
esp_err_t sdmmc_host_deinit_slot(int);
esp_err_t sdmmc_host_get_state(sdmmc_host_state_t*);
inline sdmmc_host_t fakeDefaultHost() {
  sdmmc_host_t h = {};
  h.flags = 63;
  h.slot = 1;
  h.max_freq_khz = 20000;
  h.io_voltage = 3.3f;
  h.init = sdmmc_host_init;
  h.deinit_p = sdmmc_host_deinit_slot;
  return h;
}
#define SDMMC_HOST_DEFAULT() fakeDefaultHost()
struct sdmmc_slot_config_t { int clk,cmd,d0,d1,d2,d3,d4,d5,d6,d7,cd,wp; uint8_t width; uint32_t flags; };
esp_err_t sdmmc_host_init_slot(int, const sdmmc_slot_config_t*);
struct sdmmc_card_t {
  sdmmc_host_t host;
  struct { uint32_t capacity; int sector_size; } csd;
  struct { char name[8]; int serial; } cid;
};
struct esp_vfs_fat_sdmmc_mount_config_t {
  bool format_if_mount_failed; int max_files; size_t allocation_unit_size;
  bool disk_status_check_enable, use_one_fat;
};
esp_err_t esp_vfs_fat_sdmmc_mount(const char*,const sdmmc_host_t*,const void*,
  const esp_vfs_fat_sdmmc_mount_config_t*,sdmmc_card_t**);
esp_err_t esp_vfs_fat_sdcard_unmount(const char*, sdmmc_card_t*);
esp_err_t sdmmc_get_status(sdmmc_card_t*);
esp_err_t sdmmc_card_init(const sdmmc_host_t*, sdmmc_card_t*);
struct FakeLdo {};
using esp_ldo_channel_handle_t = FakeLdo*;
struct esp_ldo_channel_config_t {
  int chan_id, voltage_mv;
  struct { uint32_t adjustable:1; uint32_t owned_by_hw:1; uint32_t bypass:1; } flags;
};
esp_err_t esp_ldo_acquire_channel(const esp_ldo_channel_config_t*,esp_ldo_channel_handle_t*);
esp_err_t esp_ldo_release_channel(esp_ldo_channel_handle_t);
esp_err_t gpio_set_level(gpio_num_t,int);
esp_err_t gpio_set_direction(gpio_num_t,int);
void vTaskDelay(unsigned);
#define pdMS_TO_TICKS(ms) (ms)
#define SDMMC_SLOT0_IOMUX_PIN_NUM_CLK 43
#define SDMMC_SLOT0_IOMUX_PIN_NUM_CMD 44
#define SDMMC_SLOT0_IOMUX_PIN_NUM_D0 39
#define SDMMC_SLOT0_IOMUX_PIN_NUM_D1 40
#define SDMMC_SLOT0_IOMUX_PIN_NUM_D2 41
#define SDMMC_SLOT0_IOMUX_PIN_NUM_D3 42
#ifndef FF_USE_LABEL
#define FF_USE_LABEL 1
#endif
#define FF_LFN_UNICODE 2
#define FF_VOLUMES 8
using BYTE = unsigned char;
using TCHAR = char;
using DWORD = unsigned long;
using FRESULT = int;
constexpr FRESULT FR_OK = 0;
#define FF_DRV_NOT_USED 0xFF
struct FATFS { bool alive; };
struct esp_vfs_fat_conf_t { const char* base_path; const char* fat_drive; size_t max_files; };
esp_err_t esp_vfs_fat_register_cfg(const esp_vfs_fat_conf_t*, FATFS**);
esp_err_t esp_vfs_fat_unregister_path(const char*);
FRESULT f_mount(FATFS*, const TCHAR*, BYTE);
esp_err_t ff_diskio_get_drive(BYTE*);
void ff_diskio_register_sdmmc(BYTE, sdmmc_card_t*);
void ff_diskio_unregister(BYTE);
void ff_sdmmc_set_disk_status_check(BYTE, bool);
BYTE ff_diskio_get_pdrv_card(const sdmmc_card_t*);
FRESULT f_getlabel(const TCHAR*,TCHAR*,DWORD*);
