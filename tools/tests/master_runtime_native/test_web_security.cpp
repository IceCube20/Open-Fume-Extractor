#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebRequestSecurity.h"
#include <cassert>
#include <cstdio>
#include <cstring>

static bool origin(const char* value, const char* host="mcu.local:80") {
  return ofe_web_security::sameOrigin(value,strlen(value),host,strlen(host));
}
int main() {
  assert(origin(""));
  assert(origin("http://mcu.local:80"));
  assert(origin("https://mcu.local:80/config?x=1"));
  assert(origin("http://[::1]:80/a","[::1]:80"));
  assert(!origin("http://mcu.local:80.evil.test/"));
  assert(!origin("http://mcu.local:80@evil.test/"));
  assert(!origin("http://mcu.local:80\\evil.test/"));
  assert(!origin("http://mcu.local:80?x=1"));
  assert(!origin("null"));
  assert(!origin("file://mcu.local:80/"));
  assert(!origin("http://mcu.local:80",""));
  assert(!origin("http://mcu"));
  assert(!ofe_web_security::sameOrigin(nullptr,1,"mcu",3));
  assert(!ofe_web_security::sameOrigin("http://mcu",10,nullptr,3));
  puts("PASS: allocation-free HTTP origin checks, exact authority/port, IPv6, missing Host fail-closed");
}
