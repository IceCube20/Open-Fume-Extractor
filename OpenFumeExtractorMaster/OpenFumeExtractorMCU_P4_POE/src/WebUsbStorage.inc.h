#pragma once
#if defined(CONFIG_IDF_TARGET_ESP32P4)
#include "UsbStoragePolicy.h"
#include "UsbUploadBatch.h"
#include "WebUsbStorageUi.h"
#include <esp_heap_caps.h>
static ofe_usb::UploadBatch web_usb_batch;
static uint8_t* web_usb_scratch = nullptr;
static unsigned web_usb_parts = 0;
static uint32_t web_usb_upload_token = 0;
static bool web_usb_available() {
  return !master_update_active && !module_update_addr && !scheduler.firmwareUpdateActive() &&
         !master_update_restart_due_ms.load() && !hosted_c6().busy();
}
static void web_usb_reply(bool ok) {
  web.send(ok ? 200 : 409, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"USB busy, disconnected, or invalid selection\"}");
}
static bool web_usb_drive_matches() {
  uint32_t drive = 0, instance = 0;
  return web_c6_number("drive", ofe_usb::STORAGE_DRIVES - 1, drive) &&
    web_c6_number("drive_instance", UINT32_MAX, instance) && ofe_usb::matchesDrive(drive, instance);
}
static void web_usb_select_drive() {
  uint32_t generation = 0, index = 0, instance = 0;
  const bool valid = web_c6_number("generation", UINT32_MAX, generation) &&
    web_c6_number("index", ofe_usb::STORAGE_DRIVES - 1, index) && web_c6_number("instance", UINT32_MAX, instance);
  const char* error = nullptr;
  if (!web_usb_available()) error = "UPDATE_BUSY";
  else if (!valid) error = "INVALID_SELECTION";
  else ofe_usb::selectDrive(generation, index, instance, &error);
  if (!error) web_usb_reply(true);
  else web.send(409, "application/json", String("{\"ok\":false,\"code\":\"") + error + "\",\"error\":\"Drive selection rejected\"}");
}
static void web_usb_command() {
  uint32_t generation = 0, index = 0;
  const String action = web.arg("action");
  const bool valid = web_c6_number("generation", UINT32_MAX, generation) &&
    (action != "read" || web_c6_number("index", ofe_usb::MAX_FILES - 1, index));
  web_usb_reply(web_usb_available() && web_usb_drive_matches() && valid && ofe_usb::command(action, generation, index));
}
static void web_usb_begin() {
  uint32_t size = 0, generation = 0, directory = ofe_usb::DEFAULT_DIRECTORY;
  const bool destination = web_c6_number("generation", UINT32_MAX, generation) &&
    (!web.hasArg("directory") || web_c6_number("directory", ofe_usb::MAX_DIRECTORIES - 1, directory));
  const uint32_t token = web_usb_available() && web_usb_drive_matches() && destination && web_c6_number("size", ofe_usb::MAX_FILE_BYTES, size)
    ? ofe_usb::receiveBegin(web.arg("name").c_str(), size, generation, directory) : 0;
  if (!token) { web_usb_reply(false); return; }
  web.send(200, "application/json", String("{\"ok\":true,\"token\":") + token + '}');
}
static void web_usb_manage() {
  uint32_t generation = 0, index = 0, directory = 0;
  const bool valid = web_c6_number("generation", UINT32_MAX, generation) &&
    web_c6_number("index", ofe_usb::MAX_FILES - 1, index) && web_c6_number("directory", ofe_usb::MAX_DIRECTORIES - 1, directory);
  const uint32_t operation = web_usb_available() && web_usb_drive_matches() && valid
    ? ofe_usb::manage(web.arg("action"), generation, index, directory, web.arg("name").c_str()) : 0;
  if (!operation) { web_usb_reply(false); return; }
  web.send(200, "application/json", String("{\"ok\":true,\"operation\":") + operation + '}');
}
static bool web_usb_write_batch(uint32_t token, size_t offset, const uint8_t* data, size_t bytes) {
  return web_usb_available() && ofe_usb::receiveChunk(token, offset, data, bytes);
}
static void web_usb_upload() {
  HTTPUpload& upload = web.upload();
  uint32_t token = 0, offset = 0;
  if (upload.status == UPLOAD_FILE_START) {
    // One lifetime PSRAM allocation, shared only by the serialized HTTP task.
    if (!web_usb_scratch)
      web_usb_scratch = static_cast<uint8_t*>(heap_caps_malloc(ofe_usb::TRANSFER_CHUNK_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (web_usb_parts) { web_usb_parts = 2; web_usb_batch.abort(); return; }
    web_usb_parts = 1;
    web_usb_upload_token = 0;
    if (!web_usb_available() || !web_c6_number("token", UINT32_MAX, token) ||
        !web_c6_number("offset", ofe_usb::MAX_FILE_BYTES, offset)) web_usb_batch.abort();
    else if (web_usb_batch.begin(web_usb_scratch, ofe_usb::TRANSFER_CHUNK_BYTES, token, offset)) web_usb_upload_token = token;
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    web_usb_batch.append(upload.buf, upload.currentSize, web_usb_write_batch);
  } else if (upload.status == UPLOAD_FILE_END) {
    web_usb_batch.finish(web_usb_write_batch);
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    // A disconnected browser cannot send its normal finally/release request.
    if (web_usb_upload_token) ofe_usb::release(web_usb_upload_token);
    web_usb_upload_token = 0;
    web_usb_batch.abort(); web_usb_parts = 0;
  }
}
static void web_usb_finish_upload() {
  const bool ok = web_usb_parts == 1 && web_usb_batch.complete();
  web_usb_parts = 0; web_usb_upload_token = 0; web_usb_batch.abort();
  web_usb_reply(ok);
}
static void web_usb_routes() {
  web.on("/usb", HTTP_GET, [](){
    if (web_require_auth()) {
    String html;
    web_shell_begin(html, "USB / SD", web_text("Dateiverwaltung", "File management"), "usb");
    html += F("<section class='panel' id='usb-storage' data-usb-purpose='browser'></section>");
    web_shell_end(html);
    web.send(200, "text/html; charset=utf-8", html);
    }
  });
  web.on("/usb/status", HTTP_GET, [](){ if (web_require_auth()) web.send(200, "application/json", ofe_usb::statusJson(developer_mode_enabled)); });
  web.on("/usb/ui.js", HTTP_GET, [](){ if (web_require_auth()) { web.sendHeader("Cache-Control", "no-store"); web.send(200, "application/javascript", OFE_USB_UI); } });
  web.on("/usb/command", HTTP_POST, [](){ if (web_require_auth()) web_usb_command(); });
  web.on("/usb/drive", HTTP_POST, [](){ if (web_require_auth()) web_usb_select_drive(); });
  web.on("/usb/manage", HTTP_POST, [](){ if (web_require_auth()) web_usb_manage(); });
  web.on("/usb/write/begin", HTTP_POST, [](){ if (web_require_auth()) web_usb_begin(); });
  web.on("/usb/write/chunk", HTTP_POST, [](){ if (web_require_auth()) web_usb_finish_upload(); },
    [](){ if (web_require_auth()) web_usb_upload(); });
  web.on("/usb/write/commit", HTTP_POST, [](){ if (web_require_auth()) { uint32_t t = 0; web_usb_reply(web_usb_available() && web_c6_number("token", UINT32_MAX, t) && ofe_usb::receiveCommit(t)); } });
  web.on("/usb/release", HTTP_POST, [](){ if (web_require_auth()) { uint32_t t = 0; web_usb_reply(web_c6_number("token", UINT32_MAX, t) && ofe_usb::release(t)); } });
  web.on("/usb/file", HTTP_GET, [](){ if (web_require_auth()) { uint32_t t = 0; if (!web_usb_available() || !web_c6_number("token", UINT32_MAX, t) || !ofe_usb::sendFile(web, t)) web_usb_reply(false); } });
}
#endif
