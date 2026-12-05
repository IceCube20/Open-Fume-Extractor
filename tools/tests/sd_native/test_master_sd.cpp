#include "MasterSdStorage.h"
#include "SdSdk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

namespace {
sdmmc_card_t* card = nullptr;
FATFS fs = {};
FakeLdo ldo;
int deinitCalls = 0, probes = 0, labels = 0, power = 1, refs = 0, logs = 0, hostCalls = 0;
bool hostInitialized = true, c6 = true, slotOwned = false, disk = false, vfs = false, fat = false;
esp_err_t cardError = ESP_OK, initError = ESP_OK, slotError = ESP_OK, probeError = ESP_OK;
esp_err_t unregisterError = ESP_OK, registerError = ESP_OK, driveError = ESP_OK;
esp_err_t ldoError = ESP_OK, releaseError = ESP_OK, gpioError = ESP_OK, deinitError = ESP_OK;
bool failLabel = false, failFat = false, failDetach = false, toggleC6InSlotInit = false, toggleC6InCardInit = false;

void expectEmpty() {
  assert(!ofe_sd::mounted() && ofe_sd::capacity() == 0);
  assert(!*ofe_sd::label() && !*ofe_sd::serial());
  assert(!slotOwned && !disk && !vfs && !fat && !fs.alive && refs == 0 && power == 1);
}
}

FakeSerial Serial;
void FakeSerial::printf(const char*, ...) { ++logs; }
const char* esp_err_to_name(esp_err_t) { return "fake error"; }
esp_err_t sdmmc_host_init() { ++hostCalls; if (initError == ESP_OK) hostInitialized = true; return initError; }
esp_err_t sdmmc_host_init_slot(int slot, const sdmmc_slot_config_t* p) {
  assert(slot == 0 && hostInitialized && !slotOwned && power == 0 && refs == 1);
  assert(!p->clk && !p->cmd && !p->d0 && !p->d1 && !p->d2 && !p->d3);
  assert(!p->d4 && !p->d5 && !p->d6 && !p->d7);
  assert(p->width == 4 && p->cd == -1 && p->wp == -1 && p->flags == 0);
  if (toggleC6InSlotInit) c6 = !c6;
  if (slotError == ESP_OK) slotOwned = true;
  return slotError;
}
esp_err_t sdmmc_host_deinit_slot(int slot) {
  assert(slot == 0 && slotOwned && !disk && !fat && !vfs);
  if (deinitError != ESP_OK) return deinitError;
  slotOwned = false; ++deinitCalls;
  if (!c6) hostInitialized = false;
  return ESP_OK;
}
esp_err_t sdmmc_card_init(const sdmmc_host_t* h, sdmmc_card_t* c) {
  assert(slotOwned && h->slot == 0 && h->max_freq_khz == 20000 && h->io_voltage == 3.3f);
  assert(h->flags == (SDMMC_HOST_FLAG_4BIT | SDMMC_HOST_FLAG_DEINIT_ARG));
  if (toggleC6InCardInit) c6 = !c6;
  card = c; card->host = *h;
  card->csd.capacity = 0x2000000; card->csd.sector_size = 512;
  memcpy(card->cid.name,"ABCDEFGH",8);
  card->cid.serial = static_cast<int>(0xFEDCBA98u);
  return cardError;
}
esp_err_t esp_ldo_acquire_channel(const esp_ldo_channel_config_t* c,esp_ldo_channel_handle_t* out) {
  assert(c->chan_id == 4 && c->voltage_mv == 3300);
  assert(!c->flags.adjustable && !c->flags.owned_by_hw && !c->flags.bypass);
  if (ldoError != ESP_OK) return ldoError;
  ++refs; *out = &ldo; return ESP_OK;
}
esp_err_t esp_ldo_release_channel(esp_ldo_channel_handle_t h) {
  assert(h == &ldo && refs == 1 && !slotOwned && !disk && !vfs && !fat);
  if (releaseError != ESP_OK) return releaseError;
  --refs; return ESP_OK;
}
esp_err_t gpio_set_level(gpio_num_t pin,int level) {
  assert(pin == 45 && refs == 1);
  if (gpioError != ESP_OK) return gpioError;
  power = level; return ESP_OK;
}
esp_err_t gpio_set_direction(gpio_num_t pin,int mode) { assert(pin == 45 && mode == GPIO_MODE_OUTPUT && power == 1); return ESP_OK; }
void vTaskDelay(unsigned ticks) { assert(ticks == 200 || ticks == 20); }
esp_err_t ff_diskio_get_drive(BYTE* d) { *d = 3; return driveError; }
void ff_diskio_register_sdmmc(BYTE d, sdmmc_card_t* c) { assert(d == 3 && c == card && slotOwned && !disk); disk = true; }
void ff_diskio_unregister(BYTE d) { assert(d == 3 && disk && !fat && !vfs); disk = false; }
void ff_sdmmc_set_disk_status_check(BYTE d, bool check) { assert(d == 3 && !check && disk); }
esp_err_t esp_vfs_fat_register_cfg(const esp_vfs_fat_conf_t* cfg, FATFS** out) {
  assert(strcmp(cfg->base_path,"/sd") == 0 && strcmp(cfg->fat_drive,"3:") == 0 && cfg->max_files == 8);
  assert(disk && !vfs && !fs.alive);
  *out = &fs;  // INVALID_STATE can return somebody else's fs; do not own it.
  if (registerError != ESP_OK) return registerError;
  fs.alive = true; vfs = true; return ESP_OK;
}
FRESULT f_mount(FATFS* f, const TCHAR* path, BYTE immediate) {
  assert(strcmp(path,"3:") == 0 && disk && vfs && fs.alive);
  if (!f) {
    assert(immediate == 0);
    if (failDetach) return 1;
    fat = false; return FR_OK;
  }
  assert(f == &fs && immediate == 1);
  fat = true;  // Failed immediate mounts can still leave the FATFS attached.
  return failFat ? 1 : FR_OK;
}
esp_err_t esp_vfs_fat_unregister_path(const char* path) {
  assert(strcmp(path,"/sd") == 0 && vfs && fs.alive && !fat);
  fs.alive = false; vfs = false;  // Real IDF 5.5.5 frees context even on error.
  return unregisterError;
}
esp_err_t sdmmc_get_status(sdmmc_card_t* c) {
  ++probes; assert(c == card && c->host.command_timeout_ms == 250 && slotOwned && fs.alive);
  return probeError;
}
BYTE ff_diskio_get_pdrv_card(const sdmmc_card_t* c) { assert(c == card && disk); return 3; }
FRESULT f_getlabel(const TCHAR* path,TCHAR* out,DWORD*) {
  ++labels; assert(strcmp(path,"3:") == 0 && fs.alive && fat);
  if (failLabel) return 1;
  memcpy(out,"SD ARCHIVE",11); return FR_OK;
}

int main() {
  expectEmpty();
  assert(!ofe_sd::healthy() && probes == 0 && ofe_sd::lastError() == ESP_ERR_INVALID_STATE);
  assert(ofe_sd::mount() && ofe_sd::mounted());
  assert(ofe_sd::capacity() == UINT64_C(17179869184) && strcmp(ofe_sd::serial(),"FEDCBA98") == 0);
#if FF_USE_LABEL
  assert(strcmp(ofe_sd::label(),"SD ARCHIVE") == 0 && labels == 1);
#else
  assert(strcmp(ofe_sd::label(),"ABCDEFGH") == 0 && labels == 0);
#endif
  assert(ofe_sd::mount() && hostCalls == 1 && probes == 0 && logs == 1);
  assert(ofe_sd::healthy() && card->host.command_timeout_ms == 0);
  probeError = ESP_ERR_TIMEOUT;
  assert(!ofe_sd::healthy() && ofe_sd::mounted() && ofe_sd::lastError() == ESP_ERR_TIMEOUT);
  assert(ofe_sd::capacity() && *ofe_sd::serial() && *ofe_sd::label() && deinitCalls == 0);
  assert(card->host.command_timeout_ms == 0);
  failDetach = true;
  ofe_sd::unmount();
  assert(ofe_sd::mounted() && fs.alive && refs == 1 && power == 0 && ofe_sd::capacity());
  assert(ofe_sd::lastError() == ESP_FAIL);
  failDetach = false; unregisterError = ESP_FAIL;
  ofe_sd::unmount(); expectEmpty();
  assert(ofe_sd::lastError() == ESP_FAIL && c6);  // Not a safe-eject success.
  const int removed = deinitCalls;
  ofe_sd::unmount(); expectEmpty(); assert(deinitCalls == removed);
  unregisterError = ESP_OK;
  for (int i = 0; i < 3; ++i) {
    cardError = ESP_ERR_TIMEOUT;
    assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_ERR_TIMEOUT);
    expectEmpty(); assert(c6);
  }
  assert(logs == 2);
  cardError = ESP_OK; slotError = ESP_ERR_INVALID_ARG; toggleC6InSlotInit = true;
  const int beforeSlotFailure = deinitCalls;
  for (int i = 0; i < 2; ++i) {
    assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_ERR_INVALID_ARG);
    expectEmpty(); assert(deinitCalls == beforeSlotFailure && hostInitialized);
    assert(c6 == (i == 1));
  }
  slotError = ESP_OK; toggleC6InSlotInit = false;
  toggleC6InCardInit = true; cardError = ESP_ERR_TIMEOUT;
  for (int i = 0; i < 2; ++i) {
    assert(!ofe_sd::mount()); expectEmpty(); assert(c6 == (i == 1));
    assert(deinitCalls == beforeSlotFailure + i + 1);
  }
  toggleC6InCardInit = false; cardError = ESP_OK; initError = ESP_FAIL;
  assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_FAIL); expectEmpty();
  initError = ESP_OK; driveError = ESP_ERR_NO_MEM;
  assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_ERR_NO_MEM); expectEmpty();
  driveError = ESP_OK; registerError = ESP_ERR_INVALID_STATE;
  assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_ERR_INVALID_STATE); expectEmpty();
  registerError = ESP_OK; failFat = true;
  assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_FAIL); expectEmpty();
  failFat = false; ldoError = ESP_FAIL;
  assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_FAIL); expectEmpty();
  ldoError = ESP_OK; gpioError = ESP_FAIL;
  assert(!ofe_sd::mount() && ofe_sd::lastError() == ESP_FAIL); expectEmpty();
  gpioError = ESP_OK; failLabel = true;
  assert(ofe_sd::mount() && strcmp(ofe_sd::label(),"ABCDEFGH") == 0 && ofe_sd::lastError() == ESP_OK);
  deinitError = ESP_FAIL;
  ofe_sd::unmount();
  assert(!ofe_sd::mounted() && slotOwned && refs == 1 && power == 0 && !fs.alive);
  deinitError = ESP_OK; releaseError = ESP_FAIL;
  ofe_sd::unmount(); assert(!ofe_sd::mounted() && refs == 1 && power == 1);
  releaseError = ESP_OK;
  assert(ofe_sd::mount()); ofe_sd::unmount(); expectEmpty();
  puts("MasterSdStorage native tests passed: explicit slot ownership, C6 lifecycle changes, free-on-error teardown");
}
