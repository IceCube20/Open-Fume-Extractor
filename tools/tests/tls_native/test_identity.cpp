#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <new>
#include <fstream>
#include <string>
#include <vector>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/oid.h>
#include <mbedtls/sha256.h>

struct IPAddress {
  uint8_t bytes[4];
  IPAddress(unsigned a=0,unsigned b=0,unsigned c=0,unsigned d=0):bytes{uint8_t(a),uint8_t(b),uint8_t(c),uint8_t(d)}{}
  bool operator==(const IPAddress& other)const{return memcmp(bytes,other.bytes,4)==0;}
  uint8_t operator[](size_t i)const{return bytes[i];}
};
constexpr unsigned MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_INTERNAL=4;
bool fail_heap=false;
struct tm* gmtime_r(const time_t* value,struct tm* out){return gmtime_s(out,value)==0?out:nullptr;}
void* heap_caps_malloc(size_t n,unsigned){return fail_heap?nullptr:malloc(n);}
constexpr const char* IdentityNamespace="ofehttps";
std::vector<unsigned char> stored;
bool fail_write=false,fail_open=false;
unsigned writes=0;
class Preferences {
public:
  bool begin(const char*,bool){return !fail_open;}
  size_t getBytesLength(const char*){return stored.size();}
  size_t getBytes(const char*,void* out,size_t size){if(stored.size()!=size)return 0;memcpy(out,stored.data(),size);return size;}
  size_t putBytes(const char*,const void* in,size_t size){if(fail_write)return 0;++writes;auto p=static_cast<const unsigned char*>(in);stored.assign(p,p+size);return size;}
  void end(){}
};
int deviceRandom(void*,unsigned char* out,size_t size){
  mbedtls_entropy_context entropy;mbedtls_entropy_init(&entropy);
  int result=mbedtls_entropy_func(&entropy,out,size);mbedtls_entropy_free(&entropy);return result;
}
class OfeWebTls {
public:
  struct Identity;
  uint64_t uid_=0x123456789;
  char hostname_[64]="open-fume-extractor-test",fingerprint_[65]={};
  IPAddress extra_[3]={IPAddress(192,168,4,1),IPAddress(192,168,1,12),IPAddress()};
  size_t extra_count_=3;
  Identity* identity_=nullptr;
  bool prepareIdentity(IPAddress);
  bool generateIdentity(IPAddress);
  ~OfeWebTls(){free(identity_);}
};
#include "generated_identity.inc.h"

int main(int argc,char** argv) {
  assert(argc==2);
  OfeWebTls first;assert(first.prepareIdentity(IPAddress(127,0,0,1)));
  assert(writes==1 && strlen(first.fingerprint_)==64);
  std::ofstream(std::string(argv[1])+"/server.crt")<<first.identity_->cert;
  std::ofstream(std::string(argv[1])+"/server.key")<<first.identity_->key;
  std::ofstream(std::string(argv[1])+"/fingerprint.txt")<<first.fingerprint_;
  const auto original=stored;
  OfeWebTls reboot;assert(reboot.prepareIdentity(IPAddress(127,0,0,1)));
  assert(writes==1 && stored==original && !strcmp(first.identity_->key,reboot.identity_->key));
  assert(!strcmp(first.fingerprint_,reboot.fingerprint_));
  OfeWebTls swapped;swapped.uid_=99;
  assert(!swapped.prepareIdentity(IPAddress(127,0,0,1)) && stored==original && writes==1);
  stored[0]=99;OfeWebTls invalid;assert(!invalid.prepareIdentity(IPAddress(127,0,0,1)) && writes==1);
  stored=original;auto* corrupt=reinterpret_cast<OfeWebTls::Identity*>(stored.data());
  memset(corrupt->cert,'x',sizeof(corrupt->cert));OfeWebTls bad;assert(!bad.prepareIdentity(IPAddress(127,0,0,1)));
  stored=original;corrupt=reinterpret_cast<OfeWebTls::Identity*>(stored.data());
  memset(corrupt->key,0,sizeof(corrupt->key));OfeWebTls no_key;assert(!no_key.prepareIdentity(IPAddress(127,0,0,1)));
  stored.clear();fail_write=true;OfeWebTls disk;assert(!disk.prepareIdentity(IPAddress(127,0,0,1)) && stored.empty());
  fail_write=false;OfeWebTls second;assert(second.prepareIdentity(IPAddress(127,0,0,1)));
  assert(strcmp(first.identity_->key,second.identity_->key) && strcmp(first.fingerprint_,second.fingerprint_));
  fail_heap=true;OfeWebTls memory;assert(!memory.prepareIdentity(IPAddress(127,0,0,1)));fail_heap=false;
  fail_open=true;OfeWebTls unavailable;assert(!unavailable.prepareIdentity(IPAddress(127,0,0,1)));
  puts("PASS: real certificate generation/storage with Mbed TLS 3.6.6: unique keys, reboot persistence, foreign UID/corrupt PEM/missing key/heap and NVS failures rejected");
}
