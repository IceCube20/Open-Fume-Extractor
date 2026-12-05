#include "UsbUploadBatch.h"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace ofe_usb;
int main() {
  uint8_t scratch[TRANSFER_CHUNK_BYTES];
  std::vector<uint8_t> original(HTTP_UPLOAD_CHUNK_BYTES + 1);
  for (size_t i = 0; i < original.size(); ++i) original[i] = uint8_t(i * 37);
  for (size_t bytes : {size_t(1), size_t(8192), size_t(17001), HTTP_UPLOAD_CHUNK_BYTES}) {
    for (size_t fragment : {size_t(1), size_t(1436), size_t(8192), HTTP_UPLOAD_CHUNK_BYTES}) {
      UploadBatch batch; std::vector<uint8_t> written; unsigned calls = 0;
      auto sink = [&](uint32_t token, size_t offset, const uint8_t* data, size_t count) {
        assert(token == 7 && offset == 123 + written.size() && count && count <= sizeof(scratch));
        written.insert(written.end(), data, data + count); ++calls; return true;
      };
      assert(batch.begin(scratch, sizeof(scratch), 7, 123));
      for (size_t offset = 0; offset < bytes;) {
        size_t count = bytes - offset < fragment ? bytes - offset : fragment;
        assert(batch.append(original.data() + offset, count, sink)); offset += count;
      }
      assert(!batch.complete()); assert(batch.finish(sink) && batch.complete());
      assert(written == std::vector<uint8_t>(original.begin(), original.begin() + bytes));
      assert(calls == (bytes + TRANSFER_CHUNK_BYTES - 1) / TRANSFER_CHUNK_BYTES);
      assert(!batch.append(original.data(), 1, sink) && !batch.complete());
    }
  }
  UploadBatch batch; unsigned calls = 0;
  auto sink = [&](uint32_t, size_t, const uint8_t*, size_t) { ++calls; return true; };
  assert(!batch.begin(nullptr, sizeof(scratch), 1, 0));
  assert(!batch.begin(scratch, sizeof(scratch) - 1, 1, 0));
  assert(!batch.begin(scratch, sizeof(scratch), 0, 0));
  assert(!batch.begin(scratch, sizeof(scratch), 1, MAX_FILE_BYTES + 1));
  assert(batch.begin(scratch, sizeof(scratch), 1, MAX_FILE_BYTES));
  assert(!batch.append(original.data(), 1, sink));
  assert(batch.begin(scratch, sizeof(scratch), 1, 0));
  assert(!batch.append(original.data(), original.size(), sink) && !calls);
  assert(batch.begin(scratch, sizeof(scratch), 1, 0));
  assert(batch.append(original.data(), 100, sink)); batch.abort();
  assert(!batch.finish(sink) && !batch.complete() && !calls);
  assert(batch.begin(scratch, sizeof(scratch), 1, 0));
  assert(!batch.finish(sink) && !batch.complete());
  assert(batch.begin(scratch, sizeof(scratch), 1, 0));
  assert(!batch.append(original.data(), 8192, [](uint32_t, size_t, const uint8_t*, size_t) { return false; }));
  assert(!batch.finish(sink) && !batch.complete() && !calls);
  puts("PASS: actual upload batching; byte identity, 1436-byte parser fragments, eight worker writes per 64 KiB, bounds, OOM, abort and IO failures");
}
