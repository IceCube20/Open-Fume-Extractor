#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebTlsRelay.h"
#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/MqttTlsPolicy.h"
#include <cassert>
#include <algorithm>
#include <random>
#include <vector>
#include <string>

int main() {
  std::mt19937 random(0xC6F00D);
  for(unsigned trial=0;trial<200;++trial) {
    std::vector<uint8_t> input(trial*101+1),output;
    for(auto& b:input)b=uint8_t(random());
    ofe_web_tls::Pipe<257> pipe;
    size_t at=0;const uint8_t* retry=nullptr;size_t retry_length=0;std::vector<uint8_t> retry_bytes;
    unsigned calls=0;
    for(;;) {
      bool progress=false;
      bool ok=pipe.pump([&](uint8_t* data,size_t limit)->int {
        assert(limit==257);
        if(random()%4==0)return ofe_web_tls::Again;
        size_t n=std::min({input.size()-at,limit,size_t(1+random()%199)});
        memcpy(data,input.data()+at,n);at+=n;return int(n);
      },[&](const uint8_t* data,size_t length)->int {
        if(retry){assert(data==retry&&length==retry_length&&memcmp(data,retry_bytes.data(),length)==0);retry=nullptr;}
        if(random()%3==0){retry=data;retry_length=length;retry_bytes.assign(data,data+length);return ofe_web_tls::Again;}
        size_t n=std::min(length,size_t(1+random()%31));output.insert(output.end(),data,data+n);return int(n);
      },progress);
      assert(++calls<1000000);
      if(!ok)break;
    }
    assert(output==input);
  }
  assert(!ofe_web_tls::expired(3,UINT32_MAX-2,7));
  assert(ofe_web_tls::expired(4,UINT32_MAX-2,7));
  ofe_web_tls::Pipe<> bad;
  bool progress=false;
  assert(!bad.pump([](uint8_t*,size_t n){return int(n+1);},[](const uint8_t*,size_t){return 1;},progress));
  assert(ofe_mqtt_tls::validConfig(false,String("")));
  assert(ofe_mqtt_tls::validConfig(false,String("not a certificate")));
  assert(!ofe_mqtt_tls::validConfig(true,String("")));
  assert(!ofe_mqtt_tls::validConfig(true,String("-----BEGIN CERTIFICATE-----broken")));
  assert(ofe_mqtt_tls::validConfig(true,String("-----BEGIN CERTIFICATE-----\ndata\n-----END CERTIFICATE-----")));
  assert(!ofe_mqtt_tls::validConfig(true,String(std::string(17000,'a').c_str())));
  puts("PASS: bounded TLS relay: 200 random streams, short reads/writes, backpressure retry identity, exact delivery, disconnect/oversized reads, rollover; TLS off/plain and TLS on/required CA");
}
