#pragma once
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include "WebAudioClipUi.h"
static const char* const audio_keys[] = {"startup", "warning", "error", "critical"};
static bool audio_unsigned(const char* text, uint32_t maximum, uint8_t& value, bool json = false) {
  if (!text || *text < '0' || *text > '9') return false;
  uint32_t number = 0;
  do {
    number = number * 10 + uint32_t(*text++ - '0');
    if (number > maximum) return false;
  } while (*text >= '0' && *text <= '9');
  if (json) { while (*text == ' ' || *text == '\n' || *text == '\r' || *text == '\t') ++text; }
  if (*text && (!json || (*text != ',' && *text != '}'))) return false;
  value = uint8_t(number); return true;
}
static void audio_config_json(String& json, const ofe_audio::Config& config) {
  json += F("{\"enabled\":"); json += config.enabled ? F("true") : F("false");
  json += F(",\"volume\":"); json += config.volume;
  for (unsigned i = 0; i < 4; ++i) { json += F(",\""); json += audio_keys[i]; json += F("\":"); json += uint8_t(config.sounds[i]); }
  json += F(",\"repeat\":"); json += config.repeat; json += '}';
}
static bool audio_backup_config(const String& master, ofe_audio::Config& config) {
  if (json_value_pos(master, "audio") < 0) return true;
  const String section = json_section(master, "audio");
  const int enabled = json_value_pos(section, "enabled");
  if (enabled < 0) return false;
  const char* flag = section.c_str() + enabled;
  const bool on = strncmp(flag, "true", 4) == 0, off = strncmp(flag, "false", 5) == 0;
  if (!on && !off) return false;
  flag += on ? 4 : 5;
  while (*flag == ' ' || *flag == '\r' || *flag == '\n' || *flag == '\t') ++flag;
  if (*flag != ',' && *flag != '}') return false;
  config.enabled = on;
  auto number = [&](const char* key, uint32_t maximum, uint8_t& out) {
    const int position = json_value_pos(section, key);
    return position >= 0 && audio_unsigned(section.c_str() + position, maximum, out, true);
  };
  if (!number("volume", 100, config.volume) || !number("repeat", 4, config.repeat)) return false;
  for (unsigned i = 0; i < 4; ++i) { uint8_t sound; if (!number(audio_keys[i], ofe_audio::SOUND_MAX, sound)) return false; config.sounds[i] = ofe_audio::Sound(sound); }
  return ofe_audio::valid(config);
}
static bool audio_update_busy() {
  return master_update_active || master_update_restart_due_ms.load() || scheduler.firmwareUpdateActive() || hosted_c6().busy();
}
static void web_handle_audio_status();
#include "WebAudioClips.inc.h"
static void web_handle_audio_status() {
  String json; json.reserve(640);
  json = F("{\"ok\":true,\"config\":"); audio_config_json(json, ofe_audio::configuration());
  json += F(",\"state\":"); json += uint8_t(ofe_audio::state());
  json += F(",\"playing\":"); json += ofe_audio::playing() ? F("true") : F("false");
  json += F(",\"error\":\""); json += esp_err_to_name(ofe_audio::error()); json += '"';
  audio_clips_json(json); json += '}';
  web.send(200, "application/json; charset=utf-8", json);
}
static void web_handle_audio_save() {
  if (audio_update_busy()) { web.send(409, "text/plain", "Audio unavailable during update"); return; }
  ofe_audio::Config config;
  const String enabled = web.arg("enabled");
  if ((enabled != "0" && enabled != "1") ||
      !audio_unsigned(web.arg("volume").c_str(), 100, config.volume) ||
      !audio_unsigned(web.arg("repeat").c_str(), 4, config.repeat)) {
    web.send(400, "text/plain", "Invalid audio settings"); return;
  }
  config.enabled = enabled == "1";
  for (unsigned i = 0; i < 4; ++i) {
    uint8_t sound;
    if (!audio_unsigned(web.arg(audio_keys[i]).c_str(), ofe_audio::SOUND_MAX, sound)) { web.send(400, "text/plain", "Invalid sound"); return; }
    config.sounds[i] = ofe_audio::Sound(sound);
  }
  if (!save_audio_config(config)) { web.send(507, "text/plain", "Failed to persist audio settings"); return; }
  web_handle_audio_status();
}
static void web_handle_audio_preview() {
  static std::atomic<uint32_t> last_preview{0};
  if (audio_update_busy()) { web.send(409, "text/plain", "Audio unavailable during update"); return; }
  uint8_t sound, volume;
  if (!audio_unsigned(web.arg("sound").c_str(), ofe_audio::SOUND_MAX, sound) || !audio_unsigned(web.arg("volume").c_str(), 100, volume)) {
    web.send(400, "text/plain", "Invalid preview"); return;
  }
  if (!sound || !volume) { web.send(200, "application/json", "{\"ok\":true,\"silent\":true}"); return; }
  if (ofe_audio::customSound(ofe_audio::Sound(sound))) {
    const auto clip = ofe_audio::clipInfo(ofe_audio::customSlot(ofe_audio::Sound(sound)));
    if (!clip.bytes || clip.busy) { web.send(409, "text/plain", !clip.bytes ? "Sound slot is empty" : "Sound slot is in use"); return; }
  }
  const uint32_t now = millis() | 1U;
  uint32_t previous = last_preview.load();
  do {
    if (previous && uint32_t(now - previous) < 500) { web.send(429, "text/plain", "Please wait"); return; }
  } while (!last_preview.compare_exchange_weak(previous, now));
  if (!ofe_audio::preview(ofe_audio::Sound(sound), volume)) { web.send(503, "text/plain", "Audio unavailable or higher priority alarm pending"); return; }
  web.send(202, "application/json", "{\"ok\":true}");
}

#define OFE_AUDIO_STYLE R"AUDIO(<style>
#audio-panel .audio-patterns{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px 20px;margin:18px 0}
#audio-panel .audio-field{min-width:0}#audio-panel .audio-choice{display:flex;align-items:center;gap:8px}
#audio-panel select{min-width:0;flex:1;margin:0}#audio-panel .audio-play{flex:0 0 42px;width:42px;height:42px;padding:10px;margin:0;display:inline-flex;align-items:center;justify-content:center}
#audio-panel .audio-play svg{width:22px;height:22px;fill:currentColor}#audio-panel .audio-volume{display:grid;grid-template-columns:minmax(0,1fr) 52px;align-items:center;gap:12px}
#audio-panel input[type=range]{width:100%;margin:0}#audio-panel .audio-volume output{text-align:right}#audio-panel .audio-state{margin-left:auto}
@media(max-width:650px){#audio-panel .audio-patterns{grid-template-columns:minmax(0,1fr)}#audio-panel .audio-state{margin-left:0}}
</style>)AUDIO"
#define OFE_AUDIO_SCRIPT R"AUDIO(<script>
(()=>{const form=document.getElementById('audioForm');if(!form)return;const de=form.dataset.lang!=='en',say=(a,b)=>de?a:b,$=id=>document.getElementById('audio_'+id),msg=$('message');let poll=0;
function show(text,error=false){msg.textContent=text;msg.style.color=error?'var(--bad,#ef7777)':''}
function paint(s){const labels=[say('Standby','Standby'),say('Initialisieren','Initializing'),say('Bereit','Ready'),say('Audiofehler','Audio error')];$('state').textContent=labels[s.state]||labels[0];if(s.state===3)show(s.error||labels[3],true)}
function body(){const b=new URLSearchParams(new FormData(form));b.set('enabled',$('enabled').checked?'1':'0');return b}
async function post(url,b){const r=await fetch(url,{method:'POST',headers:{'X-CSRF-Token':b.get('csrf')||window.OFE_CSRF||''},body:b,cache:'no-store'});if(!r.ok)throw Error(await r.text()||('HTTP '+r.status));return r.json()}
async function status(left=6){try{const r=await fetch('/config/audio/status',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);const s=await r.json();paint(s);if(left&&s.state!==3)poll=setTimeout(()=>status(left-1),500)}catch(e){show(e.message,true)}}
form.addEventListener('submit',async e=>{e.preventDefault();clearTimeout(poll);const b=form.querySelector('button[type=submit]');b.disabled=true;try{const s=await post('/config/audio',body());paint(s);if(s.state!==3)show(say('Gespeichert','Saved'))}catch(e){show(e.message,true)}finally{b.disabled=false}});
$('volume').addEventListener('input',()=>{$('volume_text').textContent=$('volume').value+'%'});
form.querySelectorAll('[data-preview]').forEach(button=>button.addEventListener('click',async()=>{clearTimeout(poll);button.disabled=true;try{const b=new URLSearchParams();b.set('csrf',body().get('csrf'));b.set('sound',$(button.dataset.preview).value);b.set('volume',$('volume').value);await post('/config/audio/preview',b);show('');poll=setTimeout(()=>status(),150)}catch(e){show(e.message,true)}finally{button.disabled=false}}));
})();</script>)AUDIO"
static void append_audio_settings(String& html) {
  const auto config = ofe_audio::configuration();
  html += F(OFE_AUDIO_STYLE "<section class='panel' id='audio-panel'><h2>Audio</h2><form id='audioForm' data-lang='"); html += web_lang;
  html += F("'><input type='hidden' name='csrf' value='"); html += web_csrf_token;
  html += F("'><div class='grid'><div><label><input id='audio_enabled' type='checkbox' style='width:auto;min-height:0;margin-right:8px'");
  if (config.enabled) html += F(" checked");
  html += F(">"); html += web_text("Audio aktivieren", "Enable audio");
  html += F("</label></div><div><label for='audio_volume'>"); html += web_text("Lautst\u00e4rke", "Volume");
  html += F("</label><div class='audio-volume'><input id='audio_volume' name='volume' type='range' min='0' max='100' step='1' value='"); html += config.volume;
  html += F("'><output id='audio_volume_text' for='audio_volume'>"); html += config.volume; html += F("%</output></div></div></div><div class='audio-patterns'>");
  const char* const de[] = {"Startmelodie", "Warnung", "Fehler", "Kritischer Fehler"};
  const char* const en[] = {"Startup", "Warning", "Error", "Critical error"};
  const char* const sounds_de[] = {"Aus", "Signalton", "Doppelton", "Aufsteigend", "Absteigend", "Melodie", "Gong", "Dreifachton", "Hinweissignal", "Wechselalarm", "Best\u00e4tigung", "Sonar", "Eigener Sound 1", "Eigener Sound 2", "Eigener Sound 3", "Eigener Sound 4"};
  const char* const sounds_en[] = {"Off", "Beep", "Double beep", "Rising", "Falling", "Melody", "Gong", "Triple beep", "Attention", "Alternating alarm", "Confirmation", "Sonar", "Custom sound 1", "Custom sound 2", "Custom sound 3", "Custom sound 4"};
  static_assert(sizeof(sounds_de) / sizeof(*sounds_de) == uint8_t(ofe_audio::Sound::Count), "Sound labels must cover all sounds");
  static_assert(sizeof(sounds_en) / sizeof(*sounds_en) == uint8_t(ofe_audio::Sound::Count), "Sound labels must cover all sounds");
  for (unsigned i = 0; i < 4; ++i) {
    html += F("<div class='audio-field'><label for='audio_"); html += audio_keys[i]; html += F("'>"); html += web_text(de[i], en[i]);
    html += F("</label><div class='audio-choice'><select id='audio_"); html += audio_keys[i]; html += F("' name='"); html += audio_keys[i]; html += F("'>");
    for (unsigned j = 0; j < uint8_t(ofe_audio::Sound::Count); ++j) {
      html += F("<option value='"); html += j; html += '\'';
      if (j == uint8_t(config.sounds[i])) html += F(" selected");
      html += '>'; html += web_text(sounds_de[j], sounds_en[j]); html += F("</option>");
    }
    html += F("</select><button class='audio-play' type='button' data-preview='"); html += audio_keys[i]; html += F("' title='"); html += web_text("Probeh\u00f6ren", "Preview");
    html += F("' aria-label='"); html += web_text(de[i], en[i]); html += F(": "); html += web_text("Probeh\u00f6ren", "Preview");
    html += F("'><svg viewBox='0 0 24 24' data-icon='mdi:play' aria-hidden='true'><path d='M8,5.14V19.14L19,12.14L8,5.14Z'/></svg></button></div></div>");
  }
  html += F("</div><label for='audio_repeat'>"); html += web_text("Kritischen Alarm wiederholen", "Repeat critical alarm"); html += F("</label><select id='audio_repeat' name='repeat'>");
  const char* const repeats_de[] = {"Nur einmal", "Alle 15 Sekunden", "Alle 30 Sekunden", "Alle 60 Sekunden", "Alle 120 Sekunden"};
  const char* const repeats_en[] = {"Once only", "Every 15 seconds", "Every 30 seconds", "Every 60 seconds", "Every 120 seconds"};
  for (unsigned i = 0; i < 5; ++i) {
    html += F("<option value='"); html += i; html += '\'';
    if (config.repeat == i) html += F(" selected");
    html += '>'; html += web_text(repeats_de[i], repeats_en[i]); html += F("</option>");
  }
  html += F("</select><div class='actions' style='margin-top:18px'><button type='submit'>"); html += web_text("Audio \u00fcbernehmen", "Apply audio");
  html += F("</button><span id='audio_message' class='muted' role='status'></span><span id='audio_state' class='pill audio-state'>");
  html += ofe_audio::state() == ofe_audio::State::Failed ? web_text("Audiofehler", "Audio error") : "Standby";
  html += F("</span></div></form>");
  append_audio_clip_settings(html);
  html += F("</section>" OFE_AUDIO_SCRIPT);
}
#endif
