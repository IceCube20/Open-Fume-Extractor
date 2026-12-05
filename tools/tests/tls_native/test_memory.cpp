#include <cassert>
#include <cstdio>
#include <deque>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebTlsMemory.h"

struct Pipe { std::deque<unsigned char> input;Pipe* peer=nullptr; };
static int sendBytes(void* context,const unsigned char* bytes,size_t count){
  auto* pipe=static_cast<Pipe*>(context);pipe->peer->input.insert(pipe->peer->input.end(),bytes,bytes+count);return int(count);
}
static int readBytes(void* context,unsigned char* bytes,size_t count){
  auto* pipe=static_cast<Pipe*>(context);if(pipe->input.empty())return MBEDTLS_ERR_SSL_WANT_READ;
  const size_t n=count<pipe->input.size()?count:pipe->input.size();
  for(size_t i=0;i<n;i++){bytes[i]=pipe->input.front();pipe->input.pop_front();}return int(n);
}

int main(int argc,char** argv){
  using namespace ofe_web_tls_memory;
  psram_total=0;assert(!configure());psram_total=32*1024*1024;assert(configure());
  assert(!allocate(0,1)&&!allocate(1,0)&&!allocate(SIZE_MAX,2));
  void* small=mbedtls_calloc(1,4095);assert(small&&(allocations[small].second&MALLOC_CAP_INTERNAL));
  void* large=mbedtls_calloc(16,256);assert(large&&(allocations[large].second&MALLOC_CAP_SPIRAM));
  mbedtls_free(small);mbedtls_free(large);assert(allocations.empty());
  external_failure=true;const auto calls=internal_calls;assert(!mbedtls_calloc(1,16384));assert(internal_calls==calls);external_failure=false;
  mbedtls_entropy_context entropy;mbedtls_entropy_init(&entropy);
  mbedtls_ctr_drbg_context random;mbedtls_ctr_drbg_init(&random);
  assert(mbedtls_ctr_drbg_seed(&random,mbedtls_entropy_func,&entropy,nullptr,0)==0);
  mbedtls_pk_context key;mbedtls_pk_init(&key);
  assert(mbedtls_pk_setup(&key,mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY))==0);
  assert(mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1,mbedtls_pk_ec(key),mbedtls_ctr_drbg_random,&random)==0);
  assert(mbedtls_pk_check_pair(&key,&key,mbedtls_ctr_drbg_random,&random)==0);
  mbedtls_pk_free(&key);mbedtls_ctr_drbg_free(&random);mbedtls_entropy_free(&entropy);
  assert(allocations.empty());
  for(int endpoint:{MBEDTLS_SSL_IS_SERVER,MBEDTLS_SSL_IS_CLIENT})for(int fail:{0,1}){
    mbedtls_entropy_init(&entropy);mbedtls_ctr_drbg_init(&random);
    assert(mbedtls_ctr_drbg_seed(&random,mbedtls_entropy_func,&entropy,nullptr,0)==0);
    mbedtls_ssl_context ssl;mbedtls_ssl_init(&ssl);
    mbedtls_ssl_config config;mbedtls_ssl_config_init(&config);
    assert(mbedtls_ssl_config_defaults(&config,endpoint,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT)==0);
    mbedtls_ssl_conf_rng(&config,mbedtls_ctr_drbg_random,&random);
    const auto before=external_calls;external_failure=fail;
    const int result=mbedtls_ssl_setup(&ssl,&config);
    std::fprintf(stderr,"SSL memory test: inject_oom=%d result=%d external_calls=%zu internal_calls=%zu\n",fail,result,external_calls,internal_calls);
    assert((result==0)==!fail);assert(external_calls>before);
    external_failure=false;mbedtls_ssl_free(&ssl);mbedtls_ssl_config_free(&config);
    mbedtls_ctr_drbg_free(&random);mbedtls_entropy_free(&entropy);
    assert(allocations.empty());
  }
  mbedtls_entropy_init(&entropy);mbedtls_ctr_drbg_init(&random);
  assert(mbedtls_ctr_drbg_seed(&random,mbedtls_entropy_func,&entropy,nullptr,0)==0);
  mbedtls_ssl_config config;mbedtls_ssl_config_init(&config);
  assert(mbedtls_ssl_config_defaults(&config,MBEDTLS_SSL_IS_SERVER,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT)==0);
  mbedtls_ssl_conf_rng(&config,mbedtls_ctr_drbg_random,&random);
  mbedtls_ssl_context simultaneous[4];
  for(auto& context:simultaneous){mbedtls_ssl_init(&context);assert(mbedtls_ssl_setup(&context,&config)==0);}
  for(const auto& item:allocations)if(item.second.first>=ExternalThreshold)assert(item.second.second&MALLOC_CAP_SPIRAM);
  for(auto& context:simultaneous)mbedtls_ssl_free(&context);
  mbedtls_ssl_config_free(&config);mbedtls_ctr_drbg_free(&random);mbedtls_entropy_free(&entropy);
  assert(allocations.empty());
  assert(argc==2);
  auto load=[](const std::string& file){std::ifstream in(file,std::ios::binary);assert(in);return std::string(std::istreambuf_iterator<char>(in),{});};
  const auto pem=load(std::string(argv[1])+"/server.crt"),privateKey=load(std::string(argv[1])+"/server.key");
  mbedtls_entropy_init(&entropy);mbedtls_ctr_drbg_init(&random);
  assert(mbedtls_ctr_drbg_seed(&random,mbedtls_entropy_func,&entropy,nullptr,0)==0);
  mbedtls_x509_crt certificate;mbedtls_x509_crt_init(&certificate);
  assert(mbedtls_x509_crt_parse(&certificate,reinterpret_cast<const unsigned char*>(pem.c_str()),pem.size()+1)==0);
  mbedtls_pk_init(&key);
  assert(mbedtls_pk_parse_key(&key,reinterpret_cast<const unsigned char*>(privateKey.c_str()),privateKey.size()+1,nullptr,0,mbedtls_ctr_drbg_random,&random)==0);
  mbedtls_ssl_config serverConfig,clientConfig;mbedtls_ssl_config_init(&serverConfig);mbedtls_ssl_config_init(&clientConfig);
  assert(mbedtls_ssl_config_defaults(&serverConfig,MBEDTLS_SSL_IS_SERVER,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT)==0);
  assert(mbedtls_ssl_config_defaults(&clientConfig,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT)==0);
  for(auto* c:{&serverConfig,&clientConfig}){
    mbedtls_ssl_conf_rng(c,mbedtls_ctr_drbg_random,&random);
    mbedtls_ssl_conf_min_tls_version(c,MBEDTLS_SSL_VERSION_TLS1_2);
    mbedtls_ssl_conf_max_tls_version(c,MBEDTLS_SSL_VERSION_TLS1_2);
  }
  assert(mbedtls_ssl_conf_own_cert(&serverConfig,&certificate,&key)==0);
  mbedtls_ssl_conf_ca_chain(&clientConfig,&certificate,nullptr);mbedtls_ssl_conf_authmode(&clientConfig,MBEDTLS_SSL_VERIFY_REQUIRED);
  mbedtls_ssl_context server,client;mbedtls_ssl_init(&server);mbedtls_ssl_init(&client);
  assert(mbedtls_ssl_setup(&server,&serverConfig)==0&&mbedtls_ssl_setup(&client,&clientConfig)==0);
  assert(mbedtls_ssl_set_hostname(&client,"open-fume-extractor-test.local")==0);
  Pipe a,b;a.peer=&b;b.peer=&a;mbedtls_ssl_set_bio(&server,&a,sendBytes,readBytes,nullptr);mbedtls_ssl_set_bio(&client,&b,sendBytes,readBytes,nullptr);
  int sr=MBEDTLS_ERR_SSL_WANT_READ,cr=MBEDTLS_ERR_SSL_WANT_READ;
  for(int i=0;i<10000&&(sr||cr);i++){
    if(sr)sr=mbedtls_ssl_handshake(&server);if(cr)cr=mbedtls_ssl_handshake(&client);
    assert(sr==0||sr==MBEDTLS_ERR_SSL_WANT_READ||sr==MBEDTLS_ERR_SSL_WANT_WRITE);
    assert(cr==0||cr==MBEDTLS_ERR_SSL_WANT_READ||cr==MBEDTLS_ERR_SSL_WANT_WRITE);
  }
  assert(sr==0&&cr==0&&mbedtls_ssl_get_verify_result(&client)==0);
  unsigned char source[4096],received[4096];for(size_t i=0;i<sizeof(source);i++)source[i]=static_cast<unsigned char>(i%251);
  for(size_t offset=0;offset<7*1024*1024;offset+=sizeof(source)){
    assert(mbedtls_ssl_write(&server,source,sizeof(source))==sizeof(source));
    size_t count=0;while(count<sizeof(received)){const int n=mbedtls_ssl_read(&client,received+count,sizeof(received)-count);assert(n>0);count+=n;}
    assert(memcmp(source,received,sizeof(source))==0);
  }
  mbedtls_ssl_free(&server);mbedtls_ssl_free(&client);mbedtls_ssl_config_free(&serverConfig);mbedtls_ssl_config_free(&clientConfig);
  mbedtls_pk_free(&key);mbedtls_x509_crt_free(&certificate);mbedtls_ctr_drbg_free(&random);mbedtls_entropy_free(&entropy);
  assert(allocations.empty());
  puts("PASS: real mutually communicating TLS contexts: production certificate/key, required CA+hostname verification, complete handshake and 7 MiB encrypted binary equality with the new allocator");
  puts("PASS: production TLS allocator with real Mbed TLS: small/internal, large/PSRAM, overflow/zero/no-PSRAM rejection, no large internal fallback, P-256 key generation/check and actual SSL setup/OOM/free lifecycle");
}
