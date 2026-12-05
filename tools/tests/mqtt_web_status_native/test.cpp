#include <atomic>
#include <cassert>
#include <iostream>
#include <string>
#include <thread>

static bool mqtt_tls_enabled = true, mqtt_tls_verify_enabled = true;
static std::atomic<bool> tls_busy{false};
static std::atomic<unsigned> probes{0}, unsafe_probes{0};
struct Client {
  bool connected() {
    ++probes;
    if (tls_busy.load()) ++unsafe_probes;
    return true;
  }
} mqtt_client;
#include "status.inc.h"

int main() {
  assert(web_status()=="\"mqtt_tls_verified\":false");
  for (bool tls : {false,true}) for (bool verified : {false,true}) for (bool connected : {false,true}) {
    mqtt_tls_enabled=tls; mqtt_tls_verify_enabled=verified;
    mqtt_cache_connection_status(connected);
    assert(web_status()==(tls&&verified&&connected ? "\"mqtt_tls_verified\":true" : "\"mqtt_tls_verified\":false"));
  }
  mqtt_tls_enabled=mqtt_tls_verify_enabled=true;
  mqtt_cache_connection_status(true);
  tls_busy.store(true);
  // The reference is the former real status expression. It touches a client
  // even when a simulated TLS operation is in flight; this is not mbedTLS.
  assert(old_web_status()=="\"mqtt_tls_verified\":true");
  assert(probes.load()==1&&unsafe_probes.load()==1);
  for(unsigned n=0;n<10000;++n) assert(web_status()=="\"mqtt_tls_verified\":true");
  assert(probes.load()==1&&unsafe_probes.load()==1);
  std::atomic<bool> done{false};
  std::thread owner([&] {
    for(unsigned n=0;n<200000;++n) mqtt_cache_connection_status(n&1);
    done.store(true);
  });
  while(!done.load()) {
    const auto text=web_status();
    assert(text=="\"mqtt_tls_verified\":true"||text=="\"mqtt_tls_verified\":false");
  }
  owner.join();
  assert(probes.load()==1);
  mqtt_cache_connection_status(false);
  assert(web_status()=="\"mqtt_tls_verified\":false");
  std::cout << "PASS: actual metadata/cache functions, all TLS/verify/link combinations, old unsafe probe, busy-client isolation and concurrent snapshots\n";
}
