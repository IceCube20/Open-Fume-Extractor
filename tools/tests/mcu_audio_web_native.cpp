#include "Arduino.h"
#include "MasterSettingsStore.h"
#include "MasterAudioService.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#define F(s) s
char web_lang[3] = "de", web_csrf_token[] = "test-token";
static ofe_audio::Config current;
namespace ofe_audio {
Config configuration() { return current; }
State state() { return State::Dormant; }
}
const char* web_text(const char* de, const char* en) { return !strcmp(web_lang, "de") ? de : en; }
#include "audio_web_fixture.h"
int main(int argc, char** argv) {
  assert(argc == 2);
  uint8_t value;
  for (const char* bad : {"", "-1", "+1", "101", "4294967296", "1x", "1.5", "true", "1 "})
    assert(!audio_unsigned(bad, 100, value));
  assert(audio_unsigned("100", 100, value) && value == 100);
  assert(audio_unsigned("20,", 100, value, true) && value == 20);
  assert(audio_unsigned("20 \n}", 100, value, true));
  ofe_audio::Config config;
  assert(audio_backup_config("{}", config));
  for (const char* bad : {"{\"audio\":{}}", "{\"audio\":false}", "{\"audio\":{\"enabled\":truex}}"})
    assert(!audio_backup_config(bad, config));
  current.enabled = true; current.volume = 37; current.repeat = 2;
  String json; audio_config_json(json, current);
  assert(audio_backup_config(String("{\"audio\":") + json + "}", config));
  assert(ofe_audio::pack(config) == ofe_audio::pack(current));
  for (uint8_t i = 6; i <= ofe_audio::SOUND_MAX; ++i) {
    current.sounds[0] = ofe_audio::Sound(i);
    String extended; audio_config_json(extended, current);
    assert(audio_backup_config(String("{\"audio\":") + extended + "}", config));
    assert(config.sounds[0] == ofe_audio::Sound(i));
  }
  Preferences::reset(); Preferences prefs;
  assert(prefs.begin(MasterSettingsStore::NS_NET));
  assert(!MasterSettingsStore::loadAudioOpen(prefs).enabled && Preferences::writes == 0);
  prefs.end();
  assert(MasterSettingsStore::saveAudio(prefs, current) && !prefs.active());
  const auto writes = Preferences::writes;
  for (unsigned i = 0; i < 100; ++i) assert(MasterSettingsStore::saveAudio(prefs, current));
  assert(Preferences::writes == writes);
  config.volume = 51;
  Preferences::reject_write = Preferences::writes + 1;
  assert(!MasterSettingsStore::saveAudio(prefs, config) && !prefs.active());
  Preferences::reject_write = 0;
  assert(prefs.begin(MasterSettingsStore::NS_NET));
  assert(ofe_audio::pack(MasterSettingsStore::loadAudioOpen(prefs)) == ofe_audio::pack(current));
  prefs.end();
  Preferences::drop_write = Preferences::writes + 1;
  assert(!MasterSettingsStore::saveAudio(prefs, config)); Preferences::drop_write = 0;
  Preferences::fail_begin = true;
  assert(!MasterSettingsStore::saveAudio(prefs, config)); Preferences::fail_begin = false;
  auto& bytes = Preferences::db[MasterSettingsStore::NS_NET].at(MasterSettingsStore::KEY_AUDIO).blob;
  bytes[2] ^= 0x80;
  assert(prefs.begin(MasterSettingsStore::NS_NET));
  assert(!MasterSettingsStore::loadAudioOpen(prefs).enabled); prefs.end();
  current = {};
  for (const char* language : {"de", "en"}) {
    strcpy_s(web_lang, language);
    String html; append_audio_settings(html);
    std::ofstream file(std::string(argv[1]) + "/audio-" + language + ".html");
    file << html.c_str(); assert(file.good());
  }
  std::cout << "PASS: strict audio input/backup parsing, persistent settings/fault injection, real DE/EN forms\n";
}
