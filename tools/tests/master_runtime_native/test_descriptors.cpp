#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/OfePsramTextBuffer.h"
#include <cassert>
#include <vector>

constexpr unsigned CAP_DESCRIPTOR=1, HEAP_DIAG_CTX_WEB=1;
constexpr size_t CONTENT_LENGTH_NOT_SET=static_cast<size_t>(-2);
bool master_extmem_malloc_enabled=true,context_active=false;
void heap_diag_set_context(unsigned,const char*) {context_active=true;}
void heap_diag_clear_context(unsigned) {context_active=false;}
struct ModuleRecord {
  uint8_t addr=0x50;
  unsigned caps=CAP_DESCRIPTOR;
  bool universal_descriptor_valid=true;
  unsigned universal_descriptor_crc=123;
  const char* universal_descriptor="a\"b\nc";
};
struct {
  std::vector<ModuleRecord> modules;
  size_t count()const{return modules.size();}
  const ModuleRecord& at(size_t i)const{return modules.at(i);}
} registry;
struct {
  std::string body;
  int status=0;
  size_t declared=0;
  bool restored=false;
  void setContentLength(size_t length){if(length==size_t(CONTENT_LENGTH_NOT_SET))restored=true;else {declared=length;restored=false;}}
  void send(int code,const char*,const char* text){status=code;body=text;}
  void sendContent(const char* text,size_t length){body.assign(text,length);}
} web;
#include "generated_descriptors.inc.h"

int main() {
  registry.modules.push_back(ModuleRecord{});
  fail_all=true;
  web_handle_descriptors();
  assert(web.status==503 && web.body=="{\"error\":\"descriptor buffer unavailable\"}" && !context_active);
  fail_all=false;
  web_handle_descriptors();
  assert(web.status==200 && web.restored && web.declared==web.body.size() && !context_active);
  assert(web.body=="{\"modules\":[{\"addr\":80,\"caps\":1,\"universal_descriptor_valid\":true,\"universal_descriptor_crc\":123,\"universal_descriptor\":\"a\\\"b\\nc\"}]}");
  const auto allocations=heap_calls;
  for(unsigned i=0;i<100;++i)web_handle_descriptors();
  assert(heap_calls==allocations && String::constructions==0);
  registry.modules[0].universal_descriptor_valid=false;
  web_handle_descriptors();
  assert(web.body.find("\"universal_descriptor_valid\":false")!=std::string::npos);
  assert(web.body.find("\"universal_descriptor\":\"\"")!=std::string::npos);
  registry.modules[0].caps=0;
  web_handle_descriptors();assert(web.body=="{\"modules\":[]}");
  master_extmem_malloc_enabled=false;
  web_handle_descriptors();assert(web.status==200 && heap_calls==allocations+1);
  web_handle_descriptors();assert(web.status==200 && heap_calls==allocations+2);
  fail_all=true;
  web_handle_descriptors();assert(web.status==503 && !context_active);
  puts("PASS: actual descriptor endpoint: escaped JSON, PSRAM reuse (100 calls/no allocator calls), fresh metadata, internal fallback, allocation failure -> 503, exact body length and cleanup");
}
