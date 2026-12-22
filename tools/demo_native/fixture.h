#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>
#define CONFIG_IDF_TARGET_ESP32P4 1
#define OFE_WEB_HTTPS_ENABLE 0
#define OFE_DEVELOPER_MODE_ENABLE 0
#define F(x) x
#define FPSTR(x) x
#define PROGMEM
#define HEX 16
#define MASTER_FW_VERSION "2.2.1RC"
#define MASTER_MCU_MODEL "MCU-P4"
#define MASTER_DEFAULT_PASSWORD "not-a-real-credential"
#define OFE_STR2(x) #x
#define OFE_STR(x) OFE_STR2(x)
#define MODULE_FW_CHUNK_SIZE 188
#define MODULE_FW_DISPLAY_CHUNK_SIZE 188
#define MODULE_FW_HTTP_CHUNK_SIZE 8192
#define MASTER_FW_WEB_CHUNK_SIZE 32768
#define WL_CONNECTED 3
struct String:std::string{
 using std::string::string;
 using std::string::operator+=;
 String()=default; String(const std::string& value):std::string(value){}
 template<class T,typename std::enable_if<std::is_arithmetic<T>::value,int>::type=0>
 String(T value):std::string(std::to_string(value)){}
 template<class T> String(T value,int base){std::ostringstream s;if(base==16)s<<std::hex<<std::uppercase;s<<uint64_t(value);assign(s.str());}
 template<class T,typename std::enable_if<std::is_integral<T>::value&&!std::is_same<T,char>::value,int>::type=0>
 String& operator+=(T value){append(std::to_string(value));return *this;}
 int indexOf(const char* value,size_t from=0)const{auto p=find(value,from);return p==npos?-1:int(p);}
 int indexOf(char value,size_t from=0)const{auto p=find(value,from);return p==npos?-1:int(p);}
 bool startsWith(const char* p)const{return rfind(p,0)==0;}
 bool endsWith(const char* p)const{return size()>=strlen(p)&&compare(size()-strlen(p),strlen(p),p)==0;}
 String substring(size_t a,size_t b=std::string::npos)const{return substr(a,b==std::string::npos?b:b-a);}
 void remove(size_t a,size_t n=std::string::npos){erase(a,n);}
 void replace(const String& a,const String& b){size_t p=0;while((p=find(a,p))!=npos){std::string::replace(p,a.size(),b);p+=b.size();}}
 int toInt()const{return atoi(c_str());}
 void trim(){const auto a=find_first_not_of(" \n\r\t");if(a==npos){clear();return;}assign(substr(a,find_last_not_of(" \n\r\t")-a+1));}
 void toLowerCase(){std::transform(begin(),end(),begin(),[](unsigned char c){return char(tolower(c));});}
};
inline String operator+(const String&a,const String&b){return String(static_cast<const std::string&>(a)+static_cast<const std::string&>(b));}
inline String operator+(const String&a,const char*b){return a+String(b);}
inline String operator+(const char*a,const String&b){return String(a)+b;}
inline String operator+(const String&a,char b){return a+String(std::string(1,b));}
static String fixture_root;
static const char* fixture_literal(const char* file){static std::map<std::string,std::string> cache;auto& value=cache[file];if(value.empty()){std::ifstream f(fixture_root+"/"+file,std::ios::binary);value.assign(std::istreambuf_iterator<char>(f),{});}return value.c_str();}
static void save(const char* page,const char* lang,const String& html){std::ofstream f(fixture_root+"/"+page+"-"+lang+".html",std::ios::binary);f.write(html.data(),html.size());}
static String html_escape(String text){text.replace("&","&amp;");text.replace("<","&lt;");text.replace(">","&gt;");text.replace("\"","&quot;");text.replace("'","&#39;");return text;}
static char web_lang[3]="de",web_csrf_token[]="demo-only";
static char wifi_ssid[]="OFE Demo",wifi_password[]="",master_hostname[]="ofe-demo.invalid",master_ap_ssid[]="OFE Demo";
static char web_auth_user[]="demo",web_auth_password[]="",mqtt_host[]="broker.invalid",mqtt_user[]="",mqtt_pass[]="",mqtt_password[]="",mqtt_base_topic[]="ofe/demo",mqtt_discovery_prefix[]="homeassistant";
static String mqtt_ca_cert;
static bool web_password_change_required=false,captive_active=false,wifi_static_enabled=false,mqtt_enabled=false,mqtt_tls_enabled=false,mqtt_ha_discovery=true,status_led_enabled=true,module_power_save_enabled=true,developer_mode_enabled=false;
static unsigned mqtt_port=1883,status_led_brightness=50,status_led_brightness_pct=50,module_power_save_idle_min=1;
static void web_handle_initial_network_setup(){}
static const char* web_text(const char*,const char*);
static bool developer_override_active(){return false;}
static void web_csrf_init(){}
struct FakeWeb{String result;String arg(const char*)const{return String();}bool hasArg(const char*)const{return false;}void send(int,const char*,const String& value){result=value;}}web;
static bool web_require_auth(){return true;}
static bool web_require_config_auth(){return true;}
struct IPAddress{String text;IPAddress(const char* value="192.0.2.1"):text(value){}String toString()const{return text;}operator bool()const{return true;}};
static IPAddress wifi_static_ip,wifi_static_gateway("192.0.2.254"),wifi_static_subnet("255.255.255.0"),wifi_static_dns1("192.0.2.254"),wifi_static_dns2("0.0.0.0");
struct FakeWifi{
 int status()const{return WL_CONNECTED;}int scanComplete()const{return 1;}String SSID(int=0)const{return "OFE Demo";}int RSSI(int=0)const{return -54;}IPAddress localIP()const{return IPAddress("192.0.2.2");}
}WiFi;
struct MasterIpv4Settings{bool use_static=false;IPAddress ip,gateway,subnet,dns1,dns2;};
static MasterIpv4Settings ethernet_settings;
static const MasterIpv4Settings& master_ethernet_settings(){return ethernet_settings;}
static bool master_ethernet_supported(){return true;}
static bool master_ethernet_ready(){return true;}
static bool master_wifi_enabled(){return false;}
static IPAddress master_network_ip(){return IPAddress();}
#include "MasterHardwareInfo.h"
static MasterHardwareInfo master_hardware_info(){MasterHardwareInfo i;i.model="ESP32-P4";i.board="Waveshare ESP32-P4-WIFI6-POE-ETH";i.build_board="OFE_MCU_P4_POE";i.flash_mode="QIO";i.arduino="3.3.12";i.idf="5.5.5";i.revision=302;i.cores=2;i.cpu_mhz=400;i.flash_bytes=32U*1024*1024;i.flash_hz=80000000;i.psram_bytes=32U*1024*1024;i.psram_mhz=200;i.c6_current=0x020d01;i.c6_host=0x020c0d;i.p4=true;return i;}
#include "ModuleRegistry.h"
using namespace jbc_rs485;
struct FakeRegistry{
 std::vector<ModuleRecord> records;
 FakeRegistry(){for(auto pair:std::initializer_list<std::pair<uint8_t,uint8_t>>{{16,1},{17,9},{32,2},{33,3},{48,5},{64,6},{80,7},{96,8}}){ModuleRecord m;m.addr=pair.first;m.type=pair.second;m.online=true;m.caps=CAP_FW_UPDATE;m.fw_major=1;m.fw_minor=1;m.fw_patch=1;strcpy(m.fw_suffix,"RC");records.push_back(m);}}
 uint8_t count()const{return uint8_t(records.size());}const ModuleRecord& at(uint8_t n)const{return records.at(n);}
}registry;
static const FakeRegistry& master_read_registry(){return registry;}
static String module_display_name(const ModuleRecord&m){switch(m.type){case 1:return"JBC FAE Bus DDE";case 9:return"JBC USB DDE";case 2:return"Fan/IO";case 3:return"Fan/IO Pro";case 5:return"Weller Zero Smog";case 6:return"Display P4 800x480";case 7:return"Universal RS232";case 8:return"Modbus RTU";default:return"Module";}}
static String module_addr_display_name(const ModuleRecord&m){return String("0x")+String(m.addr,HEX)+" "+module_display_name(m);}
struct FakeScheduler{bool powerSaveActive()const{return false;}bool firmwareUpdateActive()const{return false;}}scheduler;
static const FakeScheduler& master_read_scheduler(){return scheduler;}
struct FakeDisplayWifi{bool active(uint8_t addr)const{return addr==64;}}master_display_wifi;
namespace ofe_audio{
 constexpr unsigned CLIP_SLOTS=4;
 enum class State{Ready,Failed};
 inline State state(){return State::Ready;}
 enum class Sound:uint8_t{Off,Beep,Double,Rising,Falling,Melody,Gong,Triple,Attention,Alternating,Confirmation,Sonar,Custom1,Custom2,Custom3,Custom4,Count};
 struct Config{bool enabled=false;uint8_t volume=20;Sound sounds[4]={Sound::Melody,Sound::Beep,Sound::Double,Sound::Gong};uint8_t repeat=0;};
 inline Config configuration(){return Config();}
}
static const char* const audio_keys[]={"startup","warning","error","critical"};
static bool web_c6_approved_2131(){return true;}
static bool web_c6_trial_allowed(){return false;}
namespace ofe_c6{
constexpr uint32_t VERSION=0x020c0d,TEST_VERSION=0x020d01,IMAGE_SIZE=1226976,TEST_SIZE=1244160;
constexpr const char* VERSION_TEXT="2.12.13";
constexpr const char* RECOVERY_URL="https://docs.waveshare.com/ESP32-P4-Module-DEV-KIT/FAQ";
constexpr const char* URL="",*TEST_URL="",*SHA256_TEXT="",*TEST_SHA256_TEXT="",*CATALOG_URL="/demo-c6-catalog";
constexpr const char* BOARD="waveshare-p4-wifi6-poe-eth-v3",*APPROVED_2131_BOARD="waveshare-p4-wifi6-poe-eth-v3.2",*ARDUINO_VERSION_TEXT="3.3.12",*IDF_VERSION_TEXT="5.5.5";
}
