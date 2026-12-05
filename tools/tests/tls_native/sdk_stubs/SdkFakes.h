#pragma once
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#ifdef _MSC_VER
#define strcasecmp _stricmp
#endif
using esp_err_t = int;
constexpr int ESP_OK=0, ESP_FAIL=-1, HTTP_ANY=INT32_MAX;
enum {HTTP_GET,HTTP_POST,HTTP_PUT,HTTP_DELETE,HTTP_PATCH,HTTP_OPTIONS,HTTP_HEAD,HTTP_TRACE};
enum esp_http_client_method_t {HTTP_METHOD_GET,HTTP_METHOD_POST,HTTP_METHOD_PUT,HTTP_METHOD_DELETE,HTTP_METHOD_PATCH,HTTP_METHOD_OPTIONS,HTTP_METHOD_HEAD};
enum {HTTP_EVENT_ON_HEADER};
struct esp_http_client_event_t {int event_id;void* user_data;char* header_key;char* header_value;};
struct esp_http_client_config_t {
  const char* url=nullptr;int timeout_ms=0,buffer_size=0,buffer_size_tx=0,max_authorization_retries=0;
  bool disable_auto_redirect=false;esp_err_t(*event_handler)(esp_http_client_event_t*)=nullptr;void* user_data=nullptr;
};
using Headers=std::map<std::string,std::string>;
inline std::string lower(std::string value){for(char& c:value)c=char(tolower((unsigned char)c));return value;}
struct httpd_req_t {
  int method=HTTP_GET;const char* uri="/state?ha=1";size_t content_len=0;void* user_ctx=nullptr;
  Headers headers{{"host","192.168.10.12"}};std::string body,output,status,type;
  Headers output_headers;size_t read=0;unsigned chunks=0;bool ended=false,send_fail=false;
};
struct FakeReply {int status=200;std::string body="{\"ok\":true}";std::vector<std::pair<std::string,std::string>> headers={{"Content-Type","application/json"},{"Connection","close"},{"Content-Length","11"}};bool complete=true,fetch_fail=false,read_fail=false;};
struct FakeClient {esp_http_client_config_t config;Headers headers;std::string url,written;esp_http_client_method_t method=HTTP_METHOD_GET;FakeReply reply;size_t offset=0;bool closed=true,no_delay=false;};
using esp_http_client_handle_t=FakeClient*;
inline FakeReply reply;
inline FakeClient* client=nullptr;
inline unsigned inits=0,cleanups=0,opens=0;
inline bool open_fail=false,write_fail=false;
inline std::vector<Headers> sent_headers;
inline esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t* c){
  assert(c->disable_auto_redirect&&c->max_authorization_retries==-1&&c->timeout_ms==3000);
  assert(c->buffer_size==2048&&c->buffer_size_tx>=2048+4096+512);
  ++inits;client=new FakeClient;client->config=*c;return client;
}
inline int esp_http_client_cleanup(FakeClient* c){++cleanups;delete c;client=nullptr;return ESP_OK;}
inline int esp_http_client_set_url(FakeClient* c,const char* value){c->url=value;assert(c->url.rfind("http://127.0.0.1:18080/",0)==0);return ESP_OK;}
inline int esp_http_client_set_method(FakeClient* c,esp_http_client_method_t m){c->method=m;return ESP_OK;}
inline int esp_http_client_set_timeout_ms(FakeClient* c,int milliseconds){assert(milliseconds==3000||milliseconds==30000);c->config.timeout_ms=milliseconds;return ESP_OK;}
inline int esp_http_client_set_header(FakeClient* c,const char* name,const char* value){c->headers[lower(name)]=value;return ESP_OK;}
inline int esp_http_client_delete_header(FakeClient* c,const char* name){c->headers.erase(lower(name));return ESP_OK;}
inline int esp_http_client_open(FakeClient* c,int length){
  ++opens;assert(length>=0);c->reply=reply;c->offset=0;c->written.clear();c->closed=false;c->no_delay=false;sent_headers.push_back(c->headers);return open_fail?ESP_FAIL:ESP_OK;
}
inline int esp_http_client_close(FakeClient* c){c->closed=true;return ESP_OK;}
inline int esp_http_client_get_socket(FakeClient* c){assert(!c->closed);return 11;}
constexpr int IPPROTO_TCP=6,TCP_NODELAY=1;
inline int setsockopt(int fd,int proto,int option,const void* value,size_t size){assert(fd==11&&proto==IPPROTO_TCP&&option==TCP_NODELAY&&size==sizeof(int)&&*(const int*)value==1);client->no_delay=true;return 0;}
inline int esp_http_client_write(FakeClient* c,const char* data,int size){assert(c->no_delay);if(write_fail)return -1;int n=std::min(37,size);c->written.append(data,n);return n;}
inline int64_t esp_http_client_fetch_headers(FakeClient* c){
  if(c->reply.fetch_fail)return -1;
  for(auto& h:c->reply.headers){esp_http_client_event_t e{HTTP_EVENT_ON_HEADER,c->config.user_data,h.first.data(),h.second.data()};c->config.event_handler(&e);}
  return int64_t(c->reply.body.size());
}
inline int esp_http_client_get_status_code(FakeClient* c){return c->reply.status;}
inline int esp_http_client_read(FakeClient* c,char* data,int size){
  if(c->reply.read_fail)return -1;size_t n=std::min({size_t(size),size_t(173),c->reply.body.size()-c->offset});
  memcpy(data,c->reply.body.data()+c->offset,n);c->offset+=n;return int(n);
}
inline bool esp_http_client_is_complete_data_received(FakeClient* c){return c->reply.complete;}
inline size_t httpd_req_get_hdr_value_len(httpd_req_t* r,const char* n){auto h=r->headers.find(lower(n));return h==r->headers.end()?0:h->second.size();}
inline int httpd_req_get_hdr_value_str(httpd_req_t* r,const char* n,char* out,size_t cap){auto h=r->headers.find(lower(n));if(h==r->headers.end()||h->second.size()>=cap)return ESP_FAIL;memcpy(out,h->second.c_str(),h->second.size()+1);return ESP_OK;}
inline int httpd_req_recv(httpd_req_t* r,char* out,size_t size){size_t n=std::min({size,size_t(151),r->body.size()-r->read});memcpy(out,r->body.data()+r->read,n);r->read+=n;return int(n);}
inline int httpd_resp_set_status(httpd_req_t* r,const char* s){r->status=s;return ESP_OK;}
inline int httpd_resp_set_type(httpd_req_t* r,const char* s){r->type=s;return ESP_OK;}
inline int httpd_resp_set_hdr(httpd_req_t* r,const char* n,const char* v){r->output_headers[lower(n)]=v;return ESP_OK;}
inline int httpd_resp_send(httpd_req_t* r,const char* data,size_t size){if(data)r->output.append(data,size);r->ended=true;return r->send_fail?ESP_FAIL:ESP_OK;}
inline int httpd_resp_send_chunk(httpd_req_t* r,const char* data,size_t size){if(r->send_fail)return ESP_FAIL;if(data){r->output.append(data,size);++r->chunks;}else r->ended=true;return ESP_OK;}
