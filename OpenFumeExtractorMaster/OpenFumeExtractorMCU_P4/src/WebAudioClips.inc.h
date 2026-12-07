#pragma once
#if defined(CONFIG_IDF_TARGET_ESP32P4)
static uint32_t web_audio_clip_token = 0;
static unsigned web_audio_clip_parts = 0;
static bool web_audio_clip_complete = false;
static char web_audio_clip_request[25]{};
static void web_audio_clip_abort() {
  ofe_audio::clipUploadAbort(web_audio_clip_token);
  web_audio_clip_token = 0; web_audio_clip_parts = 0; web_audio_clip_complete = false;
  web_audio_clip_request[0] = 0;
}
static void audio_clips_json(String& json) {
  json += F(",\"clips\":[");
  for (uint8_t i = 0; i < ofe_audio::CLIP_SLOTS; ++i) {
    const auto info = ofe_audio::clipInfo(i);
    if (i) json += ',';
    json += F("{\"slot\":"); json += i;
    json += F(",\"bytes\":"); json += info.bytes;
    json += F(",\"duration_ms\":"); json += info.duration_ms;
    json += F(",\"busy\":"); json += info.busy ? F("true") : F("false"); json += '}';
  }
  json += ']';
}
static void web_handle_audio_clip_upload() {
  auto& upload = web.upload();
  if (upload.status == UPLOAD_FILE_START) {
    const String request = web.arg("request");
    if (!request.length() || request.length() >= sizeof(web_audio_clip_request)) return;
    for (unsigned i = 0; i < request.length(); ++i)
      if (!isalnum(static_cast<unsigned char>(request[i]))) return;
    // WebServer serializes requests. A fresh request ID can replace abandoned
    // multipart state; multiple files in the same request are still rejected.
    if (strcmp(web_audio_clip_request, request.c_str())) {
      web_audio_clip_abort();
      memcpy(web_audio_clip_request, request.c_str(), request.length() + 1);
    }
    if (web_audio_clip_parts) { web_audio_clip_parts = 2; ofe_audio::clipUploadAbort(web_audio_clip_token); web_audio_clip_token = 0; return; }
    web_audio_clip_parts = 1; web_audio_clip_complete = false;
    uint8_t slot = 0;
    const String size_arg = web.arg("size");
    size_t size = 0;
    if (!size_arg.length() || size_arg.length() > 6) return;
    for (unsigned i = 0; i < size_arg.length(); ++i) {
      if (size_arg[i] < '0' || size_arg[i] > '9') return;
      size = size * 10 + unsigned(size_arg[i] - '0');
    }
    if (audio_update_busy() || !audio_unsigned(web.arg("slot").c_str(), ofe_audio::CLIP_SLOTS - 1, slot)) return;
    web_audio_clip_token = ofe_audio::clipUploadBegin(slot, size);
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!web_audio_clip_token) return;
    if (audio_update_busy() || !ofe_audio::clipUploadAppend(web_audio_clip_token, upload.buf, upload.currentSize)) {
      ofe_audio::clipUploadAbort(web_audio_clip_token); web_audio_clip_token = 0;
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    web_audio_clip_complete = web_audio_clip_parts == 1 && web_audio_clip_token;
  } else if (upload.status == UPLOAD_FILE_ABORTED) web_audio_clip_abort();
}
static void web_handle_audio_clip_finish() {
  const bool ok = !audio_update_busy() && web_audio_clip_parts == 1 && web_audio_clip_complete &&
    ofe_audio::clipUploadCommit(web_audio_clip_token);
  web_audio_clip_abort();
  if (ok) web_handle_audio_status();
  else web.send(409, "text/plain; charset=utf-8", String("Sound import failed: ") + ofe_audio::clipError());
}
static void web_handle_audio_clip_delete() {
  uint8_t slot = 0;
  if (audio_update_busy() || !audio_unsigned(web.arg("slot").c_str(), ofe_audio::CLIP_SLOTS - 1, slot) || !ofe_audio::clipErase(slot)) {
    web.send(409, "text/plain; charset=utf-8", String("Sound deletion failed: ") + ofe_audio::clipError()); return;
  }
  web_handle_audio_status();
}
#endif
