#include "MasterSdStorage.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include <Arduino.h>
#include <inttypes.h>
#include <stdio.h>
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_ldo_regulator.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "diskio_impl.h"
#include "diskio_sdmmc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdmmc_cmd.h"
#include "soc/sdmmc_pins.h"

namespace ofe_sd {
namespace {
// Waveshare manufacturer schematics, MicroSD Card section (sheet 1):
// files.waveshare.com/wiki/ESP32-P4-Module-DEV-KIT/ESP32-P4-Module-DEV-KIT.pdf
// files.waveshare.com/wiki/ESP32-P4-WIFI6-POE-ETH/ESP32-P4-WIFI6-POE-ETH-Schematic.pdf
// Q1 AO3401 gate = GPIO45, active low, both boards. DEV-KIT R80=0R/R81=NC
// selects VO4 for SD1_VDD; POE uses ESP_3V3 for Q1 and VO4 for SD pullups/IO.
// Neither board may omit LDO4. Fixed 3.3 V (no UHS/DDR/voltage switching).
constexpr char kRoot[] = "/sd";
constexpr gpio_num_t kPower = GPIO_NUM_45;
constexpr int kSlot = SDMMC_HOST_SLOT_0;
#if defined(CONFIG_ESP_HOSTED_SDIO_SLOT)
static_assert(CONFIG_ESP_HOSTED_SDIO_SLOT != kSlot, "SD slot conflicts with C6 ESP-Hosted SDIO");
#endif
static_assert(SDMMC_SLOT0_IOMUX_PIN_NUM_CLK == 43 && SDMMC_SLOT0_IOMUX_PIN_NUM_CMD == 44 &&
              SDMMC_SLOT0_IOMUX_PIN_NUM_D0 == 39 && SDMMC_SLOT0_IOMUX_PIN_NUM_D1 == 40 &&
              SDMMC_SLOT0_IOMUX_PIN_NUM_D2 == 41 && SDMMC_SLOT0_IOMUX_PIN_NUM_D3 == 42,
              "Waveshare SD requires P4 slot-0 IO_MUX");
sdmmc_card_t* s_card = nullptr;
sdmmc_card_t s_cardStorage = {};
FATFS* s_fs = nullptr;
BYTE s_drive = FF_DRV_NOT_USED;
char s_drivePath[3] = {};
bool s_slotOwned = false;
bool s_diskRegistered = false;
bool s_vfsRegistered = false;
bool s_fatAttached = false;
bool s_mounted = false;
esp_ldo_channel_handle_t s_ldo = nullptr;
esp_err_t s_error = ESP_OK;
uint64_t s_capacity = 0;
char s_label[48] = {};
char s_serial[9] = {};
bool s_powerConfigured = false;
bool s_reportedMount = false;
esp_err_t s_reportedMountError = ESP_OK;

bool reportMount() {
  if (!s_reportedMount || s_reportedMountError != s_error) {
    s_reportedMount = true;
    s_reportedMountError = s_error;
    Serial.printf("[SD] FAT mount /sd: %s (0x%X), bytes=%" PRIu64 "\n",
                  esp_err_to_name(s_error), unsigned(s_error), s_capacity);
  }
  return s_mounted;
}

esp_err_t deinitSlot(int slot) {
  if (slot != kSlot) return ESP_ERR_INVALID_ARG;
  if (!s_slotOwned) return ESP_ERR_INVALID_STATE;
  const esp_err_t err = sdmmc_host_deinit_slot(kSlot);
  if (err == ESP_OK) s_slotOwned = false;
  return err;
}

void rememberCleanupError(esp_err_t err) {
  if (s_error == ESP_OK && err != ESP_OK) s_error = err;
}

void powerOff() {
  if (s_powerConfigured) {
    const esp_err_t err = gpio_set_level(kPower, 1);
    rememberCleanupError(err);
    if (err != ESP_OK) return;
    s_powerConfigured = false;
  }
  if (s_ldo) {
    esp_err_t err = esp_ldo_release_channel(s_ldo);
    rememberCleanupError(err);
    if (err == ESP_OK) s_ldo = nullptr;
  }
}

void cleanup() {
  // f_mount(NULL) still dereferences the old FATFS. Detach BEFORE VFS frees it.
  if (s_fatAttached) {
    if (f_mount(nullptr, s_drivePath, 0) != FR_OK) {
      rememberCleanupError(ESP_FAIL);
      return;
    }
    s_fatAttached = false;
  }
  s_mounted = false;
  s_capacity = 0;
  s_label[0] = s_serial[0] = '\0';
  if (s_vfsRegistered) {
    // IDF 5.5.5 frees FATFS/context even when unregister returns an error.
    // Never retain/dereference s_fs or retry unregister after this call.
    const esp_err_t err = esp_vfs_fat_unregister_path(kRoot);
    s_vfsRegistered = false;
    s_fs = nullptr;
    rememberCleanupError(err);
  }
  if (s_diskRegistered) {
    ff_diskio_unregister(s_drive);
    s_diskRegistered = false;
  }
  s_drive = FF_DRV_NOT_USED;
  if (s_slotOwned) {
    const esp_err_t err = deinitSlot(kSlot);
    rememberCleanupError(err);
    if (err != ESP_OK) return;
  }
  s_card = nullptr;
  powerOff();
}

void cacheMetadata() {
  s_capacity = static_cast<uint64_t>(s_card->csd.capacity) * s_card->csd.sector_size;
  snprintf(s_serial, sizeof(s_serial), "%08" PRIX32, static_cast<uint32_t>(s_card->cid.serial));
#if FF_USE_LABEL && (FF_LFN_UNICODE == 0 || FF_LFN_UNICODE == 2)
  // FAT drive numbers are independent of VFS roots and may already include USB.
  const BYTE drive = ff_diskio_get_pdrv_card(s_card);
  if (drive < FF_VOLUMES && drive < 10) {
    const char path[] = {static_cast<char>('0' + drive), ':', '\0'};
    TCHAR volumeLabel[48] = {};
    if (f_getlabel(path, volumeLabel, nullptr) == FR_OK) {
      snprintf(s_label, sizeof(s_label), "%s", volumeLabel);
    }
  }
#endif
  if (!s_label[0]) {
    snprintf(s_label, sizeof(s_label), "%.*s", static_cast<int>(sizeof(s_card->cid.name)), s_card->cid.name);
  }
  for (char* p = s_label; *p; ++p) {
    if (static_cast<unsigned char>(*p) < 32 || *p == 127) *p = '?';
  }
}
}  // namespace

bool mount() {
  if (s_mounted) return true;
  s_error = ESP_OK;
  if (s_ldo || s_slotOwned || s_vfsRegistered) {
    cleanup();
    if (s_error != ESP_OK || s_ldo || s_slotOwned || s_vfsRegistered) return reportMount();
  }
  // Acquire a fixed, shareable rail: unlike an adjustable SD power controller,
  // this cannot switch the shared VO4 supply to 1.8 V or evict another owner.
  esp_ldo_channel_config_t ldo = {};
  ldo.chan_id = 4;
  ldo.voltage_mv = 3300;
  s_error = esp_ldo_acquire_channel(&ldo, &s_ldo);
  if (s_error != ESP_OK) return reportMount();
  s_error = gpio_set_level(kPower, 1);
  if (s_error == ESP_OK) s_error = gpio_set_direction(kPower, GPIO_MODE_OUTPUT);
  if (s_error != ESP_OK) { powerOff(); return reportMount(); }
  s_powerConfigured = true;
  vTaskDelay(pdMS_TO_TICKS(200));
  s_error = gpio_set_level(kPower, 0);
  if (s_error != ESP_OK) { powerOff(); return reportMount(); }
  vTaskDelay(pdMS_TO_TICKS(20));

  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.slot = kSlot;
  host.flags = SDMMC_HOST_FLAG_4BIT | SDMMC_HOST_FLAG_DEINIT_ARG;
  host.max_freq_khz = 20000;
  host.deinit_p = deinitSlot;
  // P4 slot-0 IO_MUX requires ZERO pins, not GPIO_NUM_NC or explicit GPIOs.
  // Matches Arduino 3.3.12 SD_MMC.cpp BOARD_SDMMC_SLOT==0 path.
  sdmmc_slot_config_t pins = {};
  pins.cd = SDMMC_SLOT_NO_CD;
  pins.wp = SDMMC_SLOT_NO_WP;
  pins.width = 4;
  // Manual public-API mount: VFS's convenience wrapper cannot tell whether
  // init_slot succeeded before it calls deinit_slot on its failure path.
  s_error = sdmmc_host_init();
  if (s_error == ESP_OK) {
    s_error = sdmmc_host_init_slot(kSlot, &pins);
    if (s_error == ESP_OK) {
      s_slotOwned = true;
      s_cardStorage = {};
      s_card = &s_cardStorage;
      s_error = sdmmc_card_init(&host, s_card);
    }
  }
  if (s_error == ESP_OK) s_error = ff_diskio_get_drive(&s_drive);
  if (s_error == ESP_OK && (s_drive >= FF_VOLUMES || s_drive >= 10)) s_error = ESP_ERR_NO_MEM;
  if (s_error == ESP_OK) {
    s_drivePath[0] = static_cast<char>('0' + s_drive);
    s_drivePath[1] = ':';
    s_drivePath[2] = '\0';
    ff_diskio_register_sdmmc(s_drive, s_card);
    s_diskRegistered = true;
    ff_sdmmc_set_disk_status_check(s_drive, false);
    const esp_vfs_fat_conf_t config = {kRoot, s_drivePath, 8};
    FATFS* fs = nullptr;
    s_error = esp_vfs_fat_register_cfg(&config, &fs);
    if (s_error == ESP_OK) {
      s_fs = fs;
      s_vfsRegistered = true;
      // Even a failed immediate mount can leave the FATFS attached.
      s_fatAttached = true;
      if (f_mount(s_fs, s_drivePath, 1) != FR_OK) s_error = ESP_FAIL;
    }
  }
  if (s_error != ESP_OK) {
    // If init_slot failed, there is no slot reference to release. Leave any
    // zero-owner host allocation for C6/retry; never globally deinitialize it.
    cleanup();
    return reportMount();
  }
  s_mounted = true;
  cacheMetadata();
  return reportMount();
}

void unmount() {
  s_error = ESP_OK;
  cleanup();
}

bool healthy() {
  if (!s_mounted) { s_error = ESP_ERR_INVALID_STATE; return false; }
  const int oldTimeout = s_card->host.command_timeout_ms;
  s_card->host.command_timeout_ms = 250;
  s_error = sdmmc_get_status(s_card);
  s_card->host.command_timeout_ms = oldTimeout;
  return s_error == ESP_OK;
}

uint64_t capacity() { return s_capacity; }
const char* label() { return s_label; }
const char* serial() { return s_serial; }
esp_err_t lastError() { return s_error; }
bool mounted() { return s_mounted; }
}  // namespace ofe_sd
#endif
