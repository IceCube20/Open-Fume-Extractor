#pragma once
#include "MasterAudioPolicy.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include "MasterAudioClips.h"
namespace ofe_audio {
enum class State : uint8_t { Dormant, Starting, Ready, Failed };
void configure(const Config& config);
Config configuration();
bool request(Event event);
bool preview(Sound sound, uint8_t volume);
void suspend(bool active);
State state();
int32_t error();
bool playing();
}
#endif
