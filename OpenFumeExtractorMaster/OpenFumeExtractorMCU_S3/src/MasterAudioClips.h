#pragma once
#include "MasterAudioWave.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4)
namespace ofe_audio {
struct ClipInfo { uint32_t bytes = 0, duration_ms = 0; bool busy = false; };
class ClipLease {
public:
  ClipLease() = default;
  ClipLease(const ClipLease&) = delete;
  ClipLease& operator=(const ClipLease&) = delete;
  ClipLease(ClipLease&& other) noexcept;
  ~ClipLease();
  const uint8_t* data() const { return data_; }
  size_t size() const { return size_; }
  explicit operator bool() const { return data_ != nullptr; }
private:
  friend ClipLease acquireClip(uint8_t);
  int slot_ = -1;
  const uint8_t* data_ = nullptr;
  size_t size_ = 0;
};
void clipsBegin(bool filesystem_ready);
ClipLease acquireClip(uint8_t slot);
ClipInfo clipInfo(uint8_t slot);
uint32_t clipUploadBegin(uint8_t slot, size_t size);
bool clipUploadAppend(uint32_t token, const uint8_t* data, size_t size);
bool clipUploadCommit(uint32_t token);
void clipUploadAbort(uint32_t token);
void clipServiceTick();
bool clipErase(uint8_t slot);
const char* clipError();
} // namespace ofe_audio
#endif
