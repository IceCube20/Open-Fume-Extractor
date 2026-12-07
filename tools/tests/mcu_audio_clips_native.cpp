#include "MasterAudioClips.h"
#include "Arduino.h"
#include "LittleFS.h"
#include "esp_heap_caps.h"
#include <cassert>
#include <cstdio>
#define F(s) s
using namespace ofe_audio;
static std::vector<uint8_t> wav(size_t frames, int16_t value = 32767) {
  std::vector<uint8_t> data(44 + frames * 2);
  auto put16 = [&](size_t p, uint16_t n) { data[p] = uint8_t(n); data[p+1] = uint8_t(n >> 8); };
  auto put32 = [&](size_t p, uint32_t n) { put16(p, uint16_t(n)); put16(p+2, uint16_t(n >> 16)); };
  memcpy(data.data(), "RIFF", 4); put32(4, uint32_t(data.size()-8)); memcpy(data.data()+8, "WAVEfmt ", 8);
  put32(16, 16); put16(20, 1); put16(22, 1); put32(24, CLIP_RATE); put32(28, CLIP_RATE*2);
  put16(32, 2); put16(34, 16); memcpy(data.data()+36, "data", 4); put32(40, uint32_t(frames*2));
  for (size_t i = 0; i < frames; ++i) put16(44 + i*2, uint16_t(value));
  return data;
}
static uint32_t upload(uint8_t slot, const std::vector<uint8_t>& bytes) {
  const auto token = clipUploadBegin(slot, bytes.size()); assert(token);
  for (size_t offset = 0; offset < bytes.size();) {
    const auto n = std::min(size_t(127), bytes.size()-offset);
    assert(clipUploadAppend(token, bytes.data()+offset, n)); offset += n;
  }
  return token;
}
enum UploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload { UploadStatus status = UPLOAD_FILE_START; uint8_t* buf = nullptr; size_t currentSize = 0; };
struct FakeWeb {
  std::map<std::string,String> arguments; HTTPUpload data; int status = 0; String response;
  String arg(const char* name) { return arguments[name]; }
  HTTPUpload& upload() { return data; }
  void send(int code, const char*, const String& value) { status = code; response = value; }
} web;
static bool updating = false;
static bool audio_update_busy() { return updating; }
static void web_handle_audio_status() { web.send(200, "application/json", "{\"ok\":true}"); }
#include "audio_unsigned_fixture.h"
#include "WebAudioClips.inc.h"
static void startHttp(const std::vector<uint8_t>& data) {
  static unsigned request = 0; web.arguments["request"] = String(++request);
  web.arguments["slot"] = "0"; web.arguments["size"] = String(data.size());
  web.data = {UPLOAD_FILE_START}; web_handle_audio_clip_upload();
}
static void writeHttp(std::vector<uint8_t>& data) {
  web.data = {UPLOAD_FILE_WRITE, data.data(), data.size()}; web_handle_audio_clip_upload();
  web.data.status = UPLOAD_FILE_END; web_handle_audio_clip_upload();
}
int main() {
  auto old = wav(8000), next = wav(12000, -32768);
  assert(canonicalWave(old.data(), old.size()));
  for (size_t i = 0; i < 44; ++i) for (uint8_t bit = 1; bit; bit <<= 1) {
    old[i] ^= bit; assert(!canonicalWave(old.data(), old.size())); old[i] ^= bit;
  }
  assert(!canonicalWave(nullptr, old.size()) && !canonicalWave(old.data(), 43));
  assert(!canonicalWave(old.data(), old.size()-1));
  auto too_large = wav(CLIP_RATE * CLIP_SECONDS + 1);
  assert(!canonicalWave(too_large.data(), too_large.size()));
  for (const auto* bytes : {&old, &next}) {
    WavePlayer player; player.start(bytes->data(), bytes->size(), 100);
    std::vector<int16_t> result; int16_t block[322]; block[320] = 123; block[321] = 456;
    for (;;) {
      const auto n = player.render(block, 160); if (!n) break;
      assert(block[320] == 123 && block[321] == 456);
      result.insert(result.end(), block, block+n*2);
    }
    assert(result.size() == bytes->size()-44 && result[0] == 0 && result.back() == 0);
    for (size_t i = 0; i < result.size(); i += 2) assert(result[i] == result[i+1]);
    assert(result[160] == (bytes == &old ? 32767 : -32768));
  }
  assert(!clipUploadBegin(0, old.size()));
  fake_audio::files["/audio/clip1.wav"] = old;
  fake_audio::files["/audio/clip2.wav"] = {1,2,3};
  fake_audio::files["/audio/clip3.tmp"] = old;
  clipsBegin(true);
  assert(clipInfo(0).bytes == old.size() && clipInfo(0).duration_ms == 500 && !clipInfo(1).bytes);
  assert(!fake_audio::files.count("/audio/clip3.tmp") && fake_audio::allocations.size() == 1);
  {
    auto lease = acquireClip(0); assert(lease && lease.size() == old.size() && clipInfo(0).busy);
    auto moved = std::move(lease); assert(!lease && moved);
    assert(!clipUploadBegin(0, next.size()) && !clipErase(0));
    assert(!memcmp(moved.data(), old.data(), old.size()));
  }
  assert(!clipInfo(0).busy);
  fake_audio::fail_alloc = true; assert(!clipUploadBegin(0, next.size())); fake_audio::fail_alloc = false;
  assert(!clipInfo(0).busy);
  auto token = clipUploadBegin(0, next.size()); assert(token);
  assert(!clipUploadAppend(token+1, next.data(), next.size())); clipUploadAbort(token+1);
  assert(clipInfo(0).busy);
  assert(!clipUploadCommit(token)); assert(!clipInfo(0).busy && clipInfo(0).bytes == old.size());
  auto invalid = next; invalid[8] = 'X'; token = upload(0, invalid);
  assert(!clipUploadCommit(token) && fake_audio::files["/audio/clip1.wav"] == old);
  for (auto flag : {&fake_audio::fail_write, &fake_audio::fail_read, &fake_audio::fail_rename}) {
    token = upload(0, next); *flag = true;
    assert(!clipUploadCommit(token)); *flag = false;
    assert(fake_audio::files["/audio/clip1.wav"] == old && clipInfo(0).bytes == old.size());
    assert(!clipInfo(0).busy && fake_audio::allocations.size() == 1);
  }
  token = upload(0, next); fake_audio::forced_used = fake_audio::total;
  assert(!clipUploadCommit(token)); fake_audio::forced_used = 0;
  assert(clipInfo(0).bytes == old.size());
  token = clipUploadBegin(0, next.size()); assert(token);
  assert(!clipUploadAppend(token, next.data(), next.size()+1)); clipUploadAbort(token);
  assert(!clipInfo(0).busy && fake_audio::allocations.size() == 1);
  fake_audio::now = UINT32_MAX-100;
  token = clipUploadBegin(0, next.size()); assert(token);
  fake_audio::now = 1000; clipServiceTick(); assert(clipInfo(0).busy);
  fake_audio::now = 29900; clipServiceTick(); assert(!clipInfo(0).busy);
  assert(!clipUploadAppend(token, next.data(), 1) && fake_audio::allocations.size() == 1);
  token = upload(0, next); assert(clipUploadCommit(token));
  assert(fake_audio::files["/audio/clip1.wav"] == next && clipInfo(0).bytes == next.size());
  fake_audio::fail_delete = true; assert(!clipErase(0)); fake_audio::fail_delete = false;
  assert(clipErase(0) && !clipInfo(0).bytes && fake_audio::allocations.empty());
  auto maximum = wav(CLIP_RATE * CLIP_SECONDS);
  for (uint8_t slot = 0; slot < CLIP_SLOTS; ++slot) assert(clipUploadCommit(upload(slot, maximum)));
  assert(fake_audio::allocations.size() == 4 && clipInfo(3).duration_ms == 10000);
  startHttp(old); writeHttp(old); web_handle_audio_clip_finish();
  assert(web.status == 200 && fake_audio::files["/audio/clip1.wav"] == old);
  startHttp(next); writeHttp(next); web.data.status = UPLOAD_FILE_START; web_handle_audio_clip_upload();
  web_handle_audio_clip_finish(); assert(web.status == 409 && fake_audio::files["/audio/clip1.wav"] == old);
  startHttp(next); web.data.status = UPLOAD_FILE_ABORTED; web_handle_audio_clip_upload();
  assert(!clipInfo(0).busy);
  startHttp(next);
  web.data = {UPLOAD_FILE_WRITE, next.data(), 16}; web_handle_audio_clip_upload();
  startHttp(next); writeHttp(next); web_handle_audio_clip_finish();
  assert(web.status == 200 && fake_audio::files["/audio/clip1.wav"] == next);
  startHttp(old); writeHttp(old); web_handle_audio_clip_finish();
  assert(web.status == 200);
  updating = true; startHttp(next); writeHttp(next); web_handle_audio_clip_finish(); updating = false;
  assert(web.status == 409 && fake_audio::files["/audio/clip1.wav"] == old);
  web.arguments["slot"] = "0"; web_handle_audio_clip_delete(); assert(web.status == 200 && !clipInfo(0).bytes);
  for (uint8_t slot = 1; slot < CLIP_SLOTS; ++slot) assert(clipErase(slot));
  assert(fake_audio::allocations.empty());
  std::puts("PASS: real WAV parser/player and clip store: reload, leases, abort/timeout/rollover, all failure paths, multipart API, four maximum clips, no leaked PCM buffers");
}
