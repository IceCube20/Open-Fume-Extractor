#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
namespace fake_audio {
inline std::map<std::string, std::vector<uint8_t>> files;
inline bool fail_write = false, fail_read = false, fail_rename = false, fail_delete = false, directory = false;
inline size_t total = 4 * 1024 * 1024, forced_used = 0;
}
class File {
public:
  File() = default;
  explicit File(std::string name) : name_(name), open_(true) {}
  explicit operator bool() const { return open_; }
  size_t size() const { return open_ ? fake_audio::files.at(name_).size() : 0; }
  size_t read(uint8_t* data, size_t count) {
    if (!open_ || fake_audio::fail_read) return 0;
    const auto& file = fake_audio::files.at(name_);
    const size_t n = std::min(count, file.size() - position_);
    memcpy(data, file.data() + position_, n); position_ += n; return n;
  }
  size_t write(const uint8_t* data, size_t count) {
    if (!open_ || fake_audio::fail_write) return 0;
    auto& file = fake_audio::files.at(name_); file.insert(file.end(), data, data + count); return count;
  }
  void flush() {}
  void close() { open_ = false; }
private:
  std::string name_; bool open_ = false; size_t position_ = 0;
};
class FakeLittleFS {
public:
  bool exists(const char* path) const { return strcmp(path, "/audio") == 0 ? fake_audio::directory : fake_audio::files.count(path) != 0; }
  bool mkdir(const char*) { fake_audio::directory = true; return true; }
  File open(const char* path, const char* mode) {
    if (*mode == 'w') fake_audio::files[path] = {};
    if (!fake_audio::files.count(path)) return {};
    return File(path);
  }
  bool remove(const char* path) { return !fake_audio::fail_delete && fake_audio::files.erase(path) != 0; }
  bool rename(const char* old_path, const char* new_path) {
    if (fake_audio::fail_rename || !fake_audio::files.count(old_path)) return false;
    fake_audio::files[new_path] = std::move(fake_audio::files[old_path]); fake_audio::files.erase(old_path); return true;
  }
  size_t totalBytes() const { return fake_audio::total; }
  size_t usedBytes() const { size_t n = fake_audio::forced_used; for (const auto& file : fake_audio::files) n += file.second.size(); return n; }
};
inline FakeLittleFS LittleFS;
