#define OFE_WEB_HTTPS_ENABLE 1
#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/WebTlsProxy.h"
#include <cstdio>

int main(){
  {
    OfeWebTlsProxy proxy;assert(proxy.begin());
    reply.headers.push_back({"WWW-Authenticate","Basic realm=OFE"});
    reply.headers.push_back({"X-Frame-Options","DENY"});
    reply.headers.push_back({"ETag","\"123\""});
    reply.headers.push_back({"Content-Disposition","attachment; filename=test.json"});
    for(unsigned i=0;i<100;++i){
      httpd_req_t req;req.headers["authorization"]="Basic first";
      req.headers["origin"]="https://192.168.10.12";req.headers["x-csrf-token"]="token";
      assert(proxy.forward(&req)==ESP_OK&&req.output==reply.body&&req.ended);
      assert(req.output_headers.count("connection")==0&&req.output_headers.count("content-length")==0);
      assert(req.output_headers["etag"]=="\"123\""&&req.output_headers["www-authenticate"]=="Basic realm=OFE");
      assert(req.output_headers["x-frame-options"]=="DENY"&&req.type=="application/json");
    }
    assert(inits==1&&proxy.requests==100&&proxy.downloaded==100*reply.body.size());
    httpd_req_t anonymous;reply.status=401;
    assert(proxy.forward(&anonymous)==ESP_OK&&anonymous.status.rfind("401 ",0)==0);
    for(auto name:{"authorization","origin","referer","x-csrf-token","content-type","cookie"})assert(!sent_headers.back().count(name));
    assert(sent_headers.back()["host"]=="192.168.10.12");
    reply=FakeReply{};reply.body.assign(7*1024*1024,'x');reply.body[500]=0;
    reply.headers.push_back({"Content-Encoding","gzip"});
    httpd_req_t upload;upload.method=HTTP_POST;upload.uri="/usb/upload?dir=%2FOFE";
    upload.body=reply.body;upload.content_len=upload.body.size();
    upload.headers["content-type"]="multipart/form-data; boundary=abc";
    assert(proxy.forward(&upload)==ESP_OK&&client->written==upload.body&&upload.output==reply.body);
    assert(upload.output_headers["content-encoding"]=="gzip"&&client->closed);
    assert(client->url=="http://127.0.0.1:18080/usb/upload?dir=%2FOFE"&&proxy.uploaded==upload.body.size());
    assert(client->config.timeout_ms==30000);
    reply=FakeReply{};
    for(const char* uri:{"/update/master/chunk?offset=0","/update/module/begin","/update/c6/chunk","/usb/file?token=123","/config/import"}){
      httpd_req_t req;req.uri=uri;assert(proxy.forward(&req)==ESP_OK&&client->config.timeout_ms==30000);
    }
    for(const char* uri:{"/state","/api/ha/session","/usb-evil/file","/update-evil/chunk","/config/import-evil"}){
      httpd_req_t req;req.uri=uri;assert(proxy.forward(&req)==ESP_OK&&client->config.timeout_ms==3000);
    }
    for(int method:{HTTP_GET,HTTP_POST,HTTP_PUT,HTTP_DELETE,HTTP_PATCH,HTTP_OPTIONS,HTTP_HEAD}){
      httpd_req_t req;req.method=method;assert(proxy.forward(&req)==ESP_OK);
      assert(int(client->method)==method);if(method==HTTP_HEAD)assert(req.output.empty());
    }
    for(int status:{204,304}){httpd_req_t req;reply.status=status;assert(proxy.forward(&req)==ESP_OK&&req.output.empty());}
    reply.status=302;reply.headers.push_back({"Location","/config"});
    httpd_req_t redirect;assert(proxy.forward(&redirect)==ESP_OK&&redirect.output_headers["location"]=="/config");
    unsigned before=opens;
    for(int scenario=0;scenario<7;++scenario){
      httpd_req_t req;
      switch(scenario){
        case 0:req.uri="http://other-host/";break;
        case 1:req.headers.clear();break;
        case 2:req.headers["transfer-encoding"]="chunked";break;
        case 3:req.content_len=size_t(INT_MAX)+1;break;
        case 4:req.headers["authorization"]=std::string(2048,'x');break;
        case 5:req.headers["origin"]="https://good\r\nEvil: yes";break;
        case 6:req.method=HTTP_TRACE;break;
      }
      assert(proxy.forward(&req)==ESP_FAIL&&req.output_headers["connection"]=="close");
    }
    assert(opens==before);
    for(int scenario=0;scenario<8;++scenario){
      reply=FakeReply{};httpd_req_t req;
      switch(scenario){
        case 0:reply.fetch_fail=true;break;
        case 1:reply.read_fail=true;break;
        case 2:reply.complete=false;break;
        case 3:reply.headers.push_back({"Long",std::string(4096,'x')});break;
        case 4:for(int i=0;i<17;++i)reply.headers.push_back({"X-"+std::to_string(i),"value"});break;
        case 5:req.send_fail=true;break;
        case 6:reply.status=101;break;
        case 7:reply.headers.push_back({"Header","evil\r\nother"});break;
      }
      assert(proxy.forward(&req)==ESP_FAIL&&client->closed);
    }
    reply=FakeReply{};httpd_req_t recovered;assert(proxy.forward(&recovered)==ESP_OK&&recovered.output==reply.body);
    assert(inits==1&&proxy.errors>=15);
  }
  assert(cleanups==1);
  puts("PASS: production SDK proxy: 100 sequential requests, credential/CSRF isolation, 7 MiB binary multipart transfer, short I/O, all methods, 401/redirect/security headers, framing/size/timeout/truncation rejection and recovery; persistent frontend not closed by backend Connection: close");
}
