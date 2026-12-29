#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <type_traits>
#include <vector>
using std::min;
struct String:std::string{
 using std::string::string;
 String()=default;String(const std::string& value):std::string(value){}
 template<class T,typename std::enable_if<std::is_integral<T>::value,int>::type=0>String(T n):std::string(std::to_string(n)){}
 bool endsWith(const char* suffix)const{size_t n=strlen(suffix);return size()>=n&&compare(size()-n,n,suffix)==0;}
};
enum {HTTP_GET,HTTP_POST,UPLOAD_FILE_START,UPLOAD_FILE_WRITE,UPLOAD_FILE_END,UPLOAD_FILE_ABORTED};
constexpr int ESP_IMAGE_HEADER_MAGIC=0xe9,CONFIG_IDF_FIRMWARE_CHIP_ID=0,U_FLASH=0;
constexpr uint32_t ESP_APP_DESC_MAGIC_WORD=0xabcd5432;
struct esp_image_header_t{uint8_t magic;uint8_t reserved[11];uint16_t chip_id;uint8_t rest[10];};
struct esp_image_segment_header_t{uint32_t address,length;};
struct esp_app_desc_t{uint32_t magic_word;uint8_t reserved[44];char project_name[32];uint8_t rest[176];};
static_assert(sizeof(esp_image_header_t)==24&&sizeof(esp_app_desc_t)==256,"fixture layout");
struct esp_partition_t{uint32_t size=1024*1024,address=0x200000;};
static esp_partition_t partition;
static esp_partition_t currentPartition{1024*1024,0x10000};
static esp_app_desc_t app={ESP_APP_DESC_MAGIC_WORD,{0},"RS485_Tester_V280",{0}};
static const esp_app_desc_t* esp_app_get_description(){return &app;}
static const esp_partition_t* esp_ota_get_next_update_partition(void*){return &partition;}
static const esp_partition_t* esp_ota_get_running_partition(){return &currentPartition;}
static uint32_t now=0;
static uint32_t millis(){return now;}
static uint32_t esp_random(){return 0x1234abcd;}
static struct {String getChipModel(){return "ESP32";}unsigned restarts=0;void restart(){restarts++;}} ESP;
static String jsonEsc(String s){return s;}
static std::atomic<bool> running{false};
static const char UPDATE_PAGE[]="";
struct Upload{int status=0;size_t currentSize=0,totalSize=0;uint8_t buf[2048]={};String name="firmware",filename="tester.bin";};
using HTTPUpload=Upload;
static struct Server{
 Upload current;int code=0;String response,origin="http://tester.local",token;
 std::map<String,String> args;
 std::map<String,std::function<void()>> posts,gets,uploads;
 Upload& upload(){return current;}
 String arg(const char* key){return args[key];}
 String hostHeader(){return "tester.local";}
 String header(const char* key){return String(key)=="Origin"?origin:token;}
 void collectHeaders(const char**,size_t){}
 void sendHeader(const char*,const char*){}
 void send(int status,const char*,const String& body){code=status;response=body;}
 void send_P(int,const char*,const char*){}
 void on(const char* path,int method,std::function<void()> handler){(method==HTTP_POST?posts:gets)[path]=handler;}
 void on(const char* path,int method,std::function<void()> handler,std::function<void()> upload){on(path,method,handler);uploads[path]=upload;}
} web;
static struct Updater{
 bool active=false,failWrite=false,failEnd=false;unsigned begins=0,commits=0,aborts=0;size_t expected=0;std::vector<uint8_t> bytes;
 bool isRunning(){return active;}
 void abort(){active=false;aborts++;}
 bool begin(size_t n,int){active=true;expected=n;bytes.clear();begins++;return true;}
 size_t write(uint8_t* data,size_t n){if(failWrite)return 0;bytes.insert(bytes.end(),data,data+n);return n;}
 bool end(bool){if(failEnd||bytes.size()!=expected)return false;active=false;commits++;return true;}
} Update;
#include "firmware-under-test.inc"
static void reset(){
 firmwareUpdating=false;firmwareComplete=false;firmwareRestartAt=0;firmwareError="";firmwareStatus=400;running=false;now=0;
 web.current=Upload{};web.code=0;web.origin="http://tester.local";web.token=firmwareNonce;web.args["size"]="512";Update=Updater{};
}
static std::vector<uint8_t> image(){
 std::vector<uint8_t> bytes(512,0x55);esp_image_header_t header{};header.magic=ESP_IMAGE_HEADER_MAGIC;header.chip_id=CONFIG_IDF_FIRMWARE_CHIP_ID;
 memcpy(bytes.data(),&header,sizeof(header));memcpy(bytes.data()+32,&app,sizeof(app));return bytes;
}
static void start(){web.current.status=UPLOAD_FILE_START;firmwareUpload();}
static void feed(const std::vector<uint8_t>& bytes,size_t offset,size_t n){
 web.current.status=UPLOAD_FILE_WRITE;web.current.currentSize=n;memcpy(web.current.buf,bytes.data()+offset,n);firmwareUpload();
}
static void end(size_t size){web.current.status=UPLOAD_FILE_END;web.current.totalSize=size;firmwareUpload();web.posts["/update"]();}
int main(){
 firmwareRoutes();auto bytes=image();
 reset();start();feed(bytes,0,20);feed(bytes,20,280);feed(bytes,300,212);assert(!Update.commits);end(512);
 assert(web.code==200&&Update.commits==1&&Update.bytes==bytes&&!firmwareUpdating&&firmwareRestartAt);now=800;firmwareService();assert(ESP.restarts==1);
 reset();running=true;start();assert(!firmwareUpdating&&firmwareStatus==409&&!Update.begins);
 reset();partition.address=currentPartition.address;start();assert(firmwareStatus==400&&!Update.begins);partition.address=0x200000;
 reset();web.origin="http://foreign.test";start();assert(firmwareStatus==403&&!Update.begins);
 reset();web.token="bad";start();assert(firmwareStatus==403&&!Update.begins);
 reset();auto wrong=bytes;wrong[12]=9;start();feed(wrong,0,512);end(512);assert(web.code==422&&!Update.commits&&!Update.begins);
 reset();wrong=bytes;wrong[32+48]='X';start();feed(wrong,0,512);assert(firmwareStatus==422&&!Update.begins);
 reset();start();feed(bytes,0,400);end(400);assert(web.code==422&&!Update.commits&&!Update.active&&Update.aborts==1);
 reset();start();feed(bytes,0,400);web.current.status=UPLOAD_FILE_ABORTED;firmwareUpload();assert(!firmwareUpdating&&!Update.commits&&!Update.active);
 reset();start();feed(bytes,0,400);now=31000;firmwareService();assert(!firmwareUpdating&&firmwareStatus==408&&!Update.active);
 reset();Update.failWrite=true;start();feed(bytes,0,512);assert(!firmwareUpdating&&!Update.commits&&!Update.active&&firmwareStatus==500);
 reset();Update.failEnd=true;start();feed(bytes,0,512);end(512);assert(web.code==422&&!Update.commits&&!Update.active);
 reset();start();feed(bytes,0,400);end(400);start();feed(bytes,0,512);end(512);assert(web.code==200&&Update.commits==1);
 puts("PASS: actual OTA handlers: split header, exact byte order, commit, measurement lock, origin/token, chip/project, truncation, abort, timeout, write/validation failures, retry. Mock transport/flash only.");
}

