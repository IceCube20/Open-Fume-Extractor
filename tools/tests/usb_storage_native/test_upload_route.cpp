#define USB_MULTI_DRIVE_TEST
#include "test_transfer.cpp"
#include "UsbUploadBatch.h"

namespace ofe_usb { using ::receiveChunk; using ::release; }
enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload { unsigned status; const uint8_t* buf = nullptr; size_t currentSize = 0; } currentUpload;
struct UploadWeb { HTTPUpload& upload() { return currentUpload; } } web;
#include "upload_globals.h"
bool available = true, reply = false;
uint32_t queryToken = 0, queryOffset = 0;
bool web_usb_available() { return available; }
bool web_c6_number(const char* name, uint32_t maximum, uint32_t& value) {
  value = !strcmp(name, "token") ? queryToken : queryOffset;
  return value <= maximum;
}
void web_usb_reply(bool ok) { reply = ok; }
#include "upload_route.h"

void eventPart(unsigned status, const uint8_t* data = nullptr, size_t bytes = 0) {
  currentUpload = {status, data, bytes}; web_usb_upload();
}
int main() {
  uint8_t scratch[TRANSFER_CHUNK_BYTES]; web_usb_scratch = scratch;
  std::vector<uint8_t> data(HTTP_UPLOAD_CHUNK_BYTES + 1);
  fill(data.data(), 0, data.size());
  for (unsigned target : {0U, SD_DRIVE}) {
    reset(target == 0);
    if (target == SD_DRIVE) { ofe_sd::testAvailable = true; pump(); }
    queryToken = upload("large.dat", HTTP_UPLOAD_CHUNK_BYTES);
    queryOffset = 0; eventPart(UPLOAD_FILE_START);
    for (size_t offset = 0; offset < HTTP_UPLOAD_CHUNK_BYTES;) {
      const size_t count = std::min(size_t(1436), HTTP_UPLOAD_CHUNK_BYTES - offset);
      eventPart(UPLOAD_FILE_WRITE, data.data() + offset, count); offset += count;
    }
    eventPart(UPLOAD_FILE_END); web_usb_finish_upload();
    assert(reply && writeCalls == 8 && state->received == HTTP_UPLOAD_CHUNK_BYTES);
    commit(queryToken);
    const auto path = std::string(target == 0 ? "/usb" : "/sd") + "/large.dat";
    assert(disk.at(path).bytes == std::vector<uint8_t>(data.begin(), data.end() - 1));
  }
  for (unsigned mode = 0; mode < 4; ++mode) {
    reset(); queryToken = upload("rejected.dat", HTTP_UPLOAD_CHUNK_BYTES);
    eventPart(UPLOAD_FILE_START);
    if (mode == 0) { eventPart(UPLOAD_FILE_WRITE, data.data(), 100); eventPart(UPLOAD_FILE_ABORTED); }
    if (mode == 1) { eventPart(UPLOAD_FILE_WRITE, data.data(), data.size()); eventPart(UPLOAD_FILE_END); }
    if (mode == 2) { eventPart(UPLOAD_FILE_WRITE, data.data(), 8192); eventPart(UPLOAD_FILE_END); eventPart(UPLOAD_FILE_START); eventPart(UPLOAD_FILE_END); }
    if (mode == 3) { failWriteAfter = 0; eventPart(UPLOAD_FILE_WRITE, data.data(), 8192); eventPart(UPLOAD_FILE_END); }
    web_usb_finish_upload(); assert(!reply);
    if (mode == 0) { assert(state->cancel); pump(); clean(); }
    else cancel(queryToken);
    assert(!disk.count("/usb/rejected.dat"));
  }
  reset(); queryToken = upload("legacy.dat", 8192);
  eventPart(UPLOAD_FILE_START); eventPart(UPLOAD_FILE_WRITE, data.data(), 8192);
  eventPart(UPLOAD_FILE_END); web_usb_finish_upload(); assert(reply); commit(queryToken);
  reset(); queryToken = upload("unrelated.dat", 1);
  eventPart(UPLOAD_FILE_ABORTED); assert(!state->cancel); cancel(queryToken);
  reset(); queryToken = upload("committing.dat", 8192);
  eventPart(UPLOAD_FILE_START); eventPart(UPLOAD_FILE_WRITE, data.data(), 8192); eventPart(UPLOAD_FILE_END);
  assert(receiveCommit(queryToken)); eventPart(UPLOAD_FILE_ABORTED);
  assert(!state->cancel); pump(); clean(); assert(disk.count("/usb/committing.dat"));
  clean(); resetMsc();
  puts("PASS: actual HTTP callbacks + storage worker; USB/SD 64-KiB identity, eight writes, legacy requests, abort, oversized body, duplicate parts and media IO error");
}
