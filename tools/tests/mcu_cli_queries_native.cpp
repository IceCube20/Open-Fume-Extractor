#include "BoundedCliPrint.h"
#include "NodeCliHelp.h"
#include "node_cli_diagnostics_stub.h"
#include <assert.h>
#include <string>
#define F(x) x
#define MASTER_FW_VERSION "2.2.3RC"
#define OFE_WEB_HTTPS_ENABLE 0
static unsigned module_address=0;
#include "mcu_cli_help.inc.h"
static void master_cli_print_status(Print& out){out.println("status");}
static void master_cli_print_modules(Print& out){out.println("modules");}
static void master_cli_print_module(Print& out,uint8_t addr){module_address=addr;out.println("module");}
static void master_cli_print_heap(Print& out){out.println("heap");}
static void master_cli_print_log_mode(Print& out){out.println("log");}
static void master_cli_print_routes(Print& out){out.println("routes");}
static void master_cli_print_bus(Print& out){out.println("bus");}
static void master_cli_print_mqtt(Print& out){out.println("mqtt");}
static void master_cli_print_network(Print& out){out.println("network");}
static void master_cli_print_diagnostics(Print& out,const char* command){out.println(command);}
static void master_cli_print_faults(Print& out){out.println("faults");}
static uint64_t esp_uid64(){return 123;}
static unsigned millis(){return 10000;}
static const char* pcTaskGetName(void*){return "loopTask";}
static unsigned xPortGetCoreID(){return 1;}
static unsigned uxTaskGetStackHighWaterMark(void*){return 4096;}
#include "mcu_cli_query_dispatch.inc.h"

static std::string long_reply;
static void large_query(const char*,char* output,size_t capacity){BoundedCliPrint out(output,capacity);out.write(reinterpret_cast<const uint8_t*>(long_reply.data()),long_reply.size());out.finish();}
int main(){
 char output[1024];BoundedCliPrint out(output,sizeof(output));
 for(const char* query:{"help","?","info","status","modules","mods","module 0x20","mod 32","heap","heap status","log","routes","routing","bus","busdiag","rs485","network","network status","wifi","wifi status","mqtt","tasks","stack","webcert","resetinfo","faults","crash","crash read 12345678 0"})assert(master_cli_query(query,out));
 assert(module_address==32);
 for(const char* write:{"scan","restart","network reset","webauth reset","webcert reset confirm","log debug","log normal","monitor on","node 0x20 status"})assert(!master_cli_query(write,out));
 assert(master_cli_query_kind("module 0x") == MasterCliQuery::BadModule);
 assert(master_cli_query_kind("mod -1") == MasterCliQuery::BadModule);
 char help[4096];BoundedCliPrint web_help(help,sizeof(help));master_cli_query("help",web_help);web_help.finish();
 assert(strstr(help,"modules")&&strstr(help,"network")&&strstr(help,"mqtt")&&!strstr(help,"network reset")&&!strstr(help,"log [normal|debug]"));
 BoundedCliPrint serial_help(help,sizeof(help));master_cli_query("help",serial_help,false);serial_help.finish();
 assert(strstr(help,"network reset")&&strstr(help,"log [normal|debug]"));
 const char* emoji="\xF0\x9F\x98\x80";
 for(size_t n=1;n<4;++n)assert(ofe_node_cli::utf8Prefix(emoji,n)==0);
 assert(ofe_node_cli::utf8Prefix(emoji,4)==4);
 char small[29];BoundedCliPrint limited(small,sizeof(small));limited.write("1234567\xC3\xA4\xE2\x82\xAC" "abcdefghijklmnopqrstuvwxyz");limited.finish();
 assert(strlen(small)<sizeof(small)&&strstr(small,"[Output truncated]"));
 assert(ofe_node_cli::utf8Prefix(small,strlen(small))==strlen(small));
 BoundedCliPrint zero(nullptr,0);zero.write("safe");zero.finish();
 long_reply=std::string(181,'a')+"\xC3\xA4\xE2\x82\xAC\n"+std::string(6000,'x');
 ofe_node_cli::BasicSession<8192,true> session;
 uint8_t request[11]={ofe_node_cli::Version},response[192];ofe_node_cli::put32(request+1,19);memcpy(request+7,"help",4);
 uint16_t offset=0;std::string combined;ofe_node_cli::Page page;
 for(unsigned packet=0;packet<48;++packet){
   ofe_node_cli::put16(request+5,offset);const uint8_t n=session.handle(request,offset?7:11,100+packet,false,large_query,response);
   assert(ofe_node_cli::decode(response,n,19,offset,page,8192,false));
   assert(page.total==long_reply.size()&&ofe_node_cli::utf8Prefix(page.text,page.count)==page.count);
   if(!offset){assert(page.count==181);ofe_node_cli::Page fan;assert(!ofe_node_cli::decode(response,n,19,offset,fan));}
   combined.append(page.text,page.count);offset+=page.count;if(offset==page.total)break;
 }
 assert(combined==long_reply);
 ofe_node_cli::BasicSession<4096,true> s3;
 ofe_node_cli::put16(request+5,0);ofe_node_cli::put32(request+1,20);
 const uint8_t n=s3.handle(request,11,100,false,large_query,response);
 assert(ofe_node_cli::decode(response,n,20,0,page,4096,false)&&page.total<=4095);
 puts("PASS: shared MCU query dispatcher, aliases/read-only boundary, bounded Print and long UTF-8 paging");
}
