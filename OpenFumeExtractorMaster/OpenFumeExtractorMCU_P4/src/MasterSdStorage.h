#pragma once
#include "sdkconfig.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include <stdint.h>
#include "esp_err.h"

namespace ofe_sd {
// Single storage-worker API; not thread safe. Never call from a browser handler.
// mount/unmount/healthy require idle storage (no open transfers or directory scans).
// No timers, retries, implicit unmounts, or formatting. The persistent VFS root is /sd.
bool mount();
void unmount();
// unmount may report an error AFTER teardown (IDF unregister frees its context
// even on error). Parent must inspect lastError(), not infer safe eject from
// !mounted(). A failed FAT detach retains a valid mount; all other teardown
// paths clear cached metadata and never retain a freed SDK pointer.
// One CMD13, bounded to 250 ms; failure leaves the mount and metadata intact.
bool healthy();
// Cached only: capacity in bytes, FAT volume label (CID name fallback), CID serial
// as eight uppercase hex digits. Zero/empty when unmounted. Pointers are static,
// contents valid until unmount. Copy into the parent's synchronized UI snapshot.
uint64_t capacity();
const char* label();
const char* serial();
// Last mount/health/cleanup result; getters do not alter it. Initially ESP_OK.
esp_err_t lastError();
bool mounted();
}  // namespace ofe_sd
#endif
