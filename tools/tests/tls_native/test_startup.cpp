#include <cassert>
#include <cstdio>
#include <string_view>
#include <vector>
using esp_err_t=int;
using httpd_handle_t=void*;
constexpr int ESP_OK=0,ESP_ERR_NOT_SUPPORTED=0x106,ESP_ERR_NO_MEM=0x101,ESP_ERR_INVALID_ARG=0x102;
struct httpd_ssl_config_t {
  bool session_tickets=false;
  int transport_mode=1;
  const char* certificate="original-certificate";
  const char* key="original-private-key";
};
static std::vector<int> results;
static std::vector<bool> requested;
static bool unexpected_handle=false;
esp_err_t httpd_ssl_start(httpd_handle_t* server,httpd_ssl_config_t* config){
  assert(config->transport_mode==1);
  assert(config->certificate==std::string_view("original-certificate"));
  assert(config->key==std::string_view("original-private-key"));
  requested.push_back(config->session_tickets);
  assert(!results.empty());const int result=results.front();results.erase(results.begin());
  if(result==ESP_OK||unexpected_handle)*server=reinterpret_cast<void*>(1234);
  return result;
}
#include "generated_https_start.inc.h"
int main(){
  assert(sdkServerTicketsAvailable()==bool(EXPECT_TICKETS));
  for(bool tickets:{false,true})for(int first:{ESP_OK,ESP_ERR_NOT_SUPPORTED,ESP_ERR_NO_MEM,ESP_ERR_INVALID_ARG}){
    for(int retry:{ESP_OK,ESP_ERR_NO_MEM}){
      httpd_ssl_config_t config;config.session_tickets=tickets;
      httpd_handle_t server=nullptr;results={first,retry};requested.clear();
      const int actual=startSdkHttps(&server,&config);
      const bool retried=tickets&&first==ESP_ERR_NOT_SUPPORTED;
      assert(actual==(retried?retry:first));
      assert(requested.size()==(retried?2:1)&&requested.front()==tickets);
      assert(config.session_tickets==(retried?false:tickets));
      if(retried)assert(!requested.back());
    }
  }
  httpd_ssl_config_t config;config.session_tickets=true;
  httpd_handle_t server=nullptr;results={ESP_ERR_NOT_SUPPORTED};requested.clear();unexpected_handle=true;
  assert(startSdkHttps(&server,&config)==ESP_ERR_NOT_SUPPORTED&&requested.size()==1);
  assert(startSdkHttps(nullptr,&config)==ESP_ERR_INVALID_ARG);
  assert(startSdkHttps(&server,nullptr)==ESP_ERR_INVALID_ARG);
  puts("PASS: production HTTPS start policy: ESP-TLS+mbedTLS capability gate, optional-ticket NOT_SUPPORTED retry, unchanged TLS/certificate/key, no retry of memory/config errors or live handle");
}
