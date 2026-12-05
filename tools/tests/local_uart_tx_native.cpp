#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include "OfeLocalUartTx.h"
static unsigned max_fill=16,calls,waits;
static size_t free_bytes=512;
static bool fail_fill,done=true,fail_drain;
static std::vector<uint8_t> accepted;
esp_err_t uart_get_tx_buffer_free_size(uart_port_t,size_t* n){*n=free_bytes;return ESP_OK;}
int uart_write_bytes(uart_port_t port,const void* data,size_t n) {
  const char* p=static_cast<const char*>(data);
  assert(port==UART_NUM_2);++calls;
  if(fail_fill)return -1;
  assert(free_bytes>=n+64);accepted.insert(accepted.end(),p,p+n);return int(n);
}
esp_err_t uart_wait_tx_done(uart_port_t,uint32_t timeout) {
  assert(timeout==0);++waits;return fail_drain?ESP_FAIL:(done?ESP_OK:ESP_ERR_TIMEOUT);
}
static void reset_driver(){max_fill=16;free_bytes=512;calls=waits=0;fail_fill=fail_drain=false;done=true;accepted.clear();}
static void queue_tests() {
  OfeLocalUartTx<33> q(UART_NUM_2);reset_driver();
  uint8_t frame[196];for(unsigned i=0;i<196;++i)frame[i]=uint8_t(i);
  assert(!q.submit(nullptr,1)&&!q.submit(frame,0)&&!q.submit(frame,197));
  assert(q.submit(frame,196));memset(frame,99,sizeof(frame));
  for(unsigned i=0;i<13;++i){unsigned before=calls;q.poll(i,300);assert(calls-before<=1);}
  assert(!q.busy()&&accepted.size()==196);
  for(unsigned i=0;i<196;++i)assert(accepted[i]==uint8_t(i));
  q.reset();reset_driver();
  for(unsigned i=0;i<33;++i){uint8_t b=uint8_t(i);assert(q.submit(&b,1));}
  assert(!q.canSubmit()&&!q.submit(frame,1));
  for(unsigned i=0;i<33;++i)assert(q.poll(i,9600));
  for(unsigned i=0;i<33;++i)assert(accepted[i]==i);
  // Failsafe cancels unsent commands, preserving one partially emitted frame.
  q.reset();reset_driver();uint8_t on[20];memset(on,7,sizeof(on));
  assert(q.submit(on,20));for(unsigned i=0;i<32;++i)assert(q.submit(on,20));
  done=false;q.poll(0,300);assert(q.busy());q.dropWaiting();done=true;
  uint8_t off=0;for(unsigned i=0;i<32;++i)assert(q.submit(&off,1));
  assert(!q.canSubmit());
  for(unsigned i=1;q.busy()&&i<50;++i)q.poll(i,300);
  assert(accepted.size()==52&&!q.busy());
  for(unsigned i=0;i<20;++i)assert(accepted[i]==7);
  for(unsigned i=20;i<52;++i)assert(!accepted[i]);
  q.reset();assert(q.submit(on,20));q.dropWaiting();assert(!q.busy());
  // Finished FIFO copy is not proof the last stop bit left the hardware.
  reset_driver();done=false;assert(q.submit(on,20));q.poll(100,300);q.poll(101,300);
  assert(q.busy());done=true;assert(q.poll(102,300)&&!q.busy());
  q.reset();reset_driver();free_bytes=0;assert(q.submit(on,20));
  q.poll(UINT32_MAX-10,300);q.poll(100,300);assert(q.healthy());
  q.poll(1041,300);assert(!q.healthy()&&!q.busy()&&!q.submit(on,20));
  q.reset();reset_driver();fail_fill=true;assert(q.submit(on,20));q.poll(1,9600);assert(!q.healthy());
  q.reset();reset_driver();fail_drain=true;max_fill=100;assert(q.submit(on,20));q.poll(1,9600);assert(!q.healthy());
  std::cout<<"PASS: production UART fixed queue, copies/order/bounds, ring backpressure, 32 safety OFFs, stop-bit drain, errors, deadlines and rollover\n";
}

namespace universal {
class String:public std::string {
 public:
  using std::string::string;using std::string::operator=;
  String()=default;String(int32_t n):std::string(std::to_string(n)){}
  void trim(){auto a=find_first_not_of(" \r\n\t");if(a==npos){clear();return;}assign(substr(a,find_last_not_of(" \r\n\t")-a+1));}
  void toLowerCase(){for(char& c:*this)c=char(std::tolower(uint8_t(c)));}
};
struct ProfileEntity {
  bool used=true,bool_value=false,command_shadow_valid=false;
  uint8_t id=20;int32_t value=0,value_on=1,value_off=0,min_value=0,max_value=100;
  uint32_t last_update_ms=55,last_repeat_ms=33,last_poll_ms=22;
  char text_value[32]{},type[16]="switch",access[4]="wo",set_cmd[64]{},set_on[64]="ON",set_off[64]="OFF",role[32]="output_enable",poll[32]{};
};
static ProfileEntity profile_entities[32];static uint8_t profile_entity_count;
static OfeLocalUartTx<33> local_tx(UART_NUM_2);
static uint32_t local_tx_count,last_local_tx_ms,profile_poll_pause_until_ms=44;
static uint8_t profile_readback_entity_id=21;
static char last_local_tx_text[32];static bool output_failsafe_active,binary,build_ok=true;
static uint32_t millis(){return 100;}
static const char* line_end_bytes(uint8_t& n){n=2;return "\r\n";}
static int active_checksum_type(){return 0;}
static bool append_active_checksum(uint8_t*,uint8_t&,uint8_t){return true;}
static void bytes_preview(const uint8_t*,uint8_t,char*,size_t){}
static void trace_log(uint8_t,uint8_t,uint8_t,const uint8_t*,uint8_t){}
static bool str_eq_ci(const char* a,const char* b){return strcmp(a,b)==0;}
static bool profile_entity_writable(const ProfileEntity& e){return strcmp(e.access,"ro")!=0;}
static bool profile_entity_readable(const ProfileEntity& e){return strcmp(e.access,"wo")!=0;}
static bool profile_uses_dhm(const ProfileEntity&){return false;}
static bool profile_output_entity(const ProfileEntity& e){return !strcmp(e.role,"output_enable");}
static int32_t profile_inverse_numeric(const ProfileEntity&,int32_t n){return n;}
static void clean_copy(char* p,size_t cap,const char* s){snprintf(p,cap,"%s",s);}
static String apply_value_template(const char* s,const char*,int32_t){return String(s);}
static void normalize_weller_command(String&,const ProfileEntity&,int32_t){}
static bool is_binary_protocol(){return binary;}
static bool binary_build_template(const char*,int32_t,uint8_t* p,uint8_t,uint8_t& n){n=1;p[0]=99;return build_ok;}
#include "universal_tx.inc.h"
static void test() {
  reset_driver();ProfileEntity e;const uint8_t one='1';
  auto before=e;
  binary=true;build_ok=false;assert(!profile_send_entity(e,&one,1));
  assert(!memcmp(&e,&before,sizeof(e))&&profile_poll_pause_until_ms==44&&profile_readback_entity_id==21);
  binary=false;assert(profile_send_entity(e,&one,1)&&e.bool_value&&e.command_shadow_valid&&local_tx.busy());
  for(unsigned i=0;local_tx.busy()&&i<10;++i)local_tx.poll(i,9600);
  assert((accepted==std::vector<uint8_t>{'O','N','\r','\n'}));
  local_tx.reset();reset_driver();uint8_t boundary[97]{};
  assert(local_send_line(boundary,96));
  assert(!local_send_line(boundary,97));
  for(unsigned i=0;local_tx.busy()&&i<10;++i)local_tx.poll(i,9600);
  assert(accepted.size()==98&&accepted[96]=='\r'&&accepted[97]=='\n');
  strcpy(e.access,"rw");e.bool_value=false;e.value=0;strcpy(e.poll,"READ");
  before=e;assert(profile_send_entity(e,&one,1));
  assert(e.bool_value==before.bool_value&&e.value==before.value&&e.last_update_ms==before.last_update_ms);
  local_tx.reset();reset_driver();
  for(unsigned i=0;i<33;++i)assert(local_tx.submit(&one,1));
  before=e;assert(!profile_send_entity(e,&one,1)&&!memcmp(&before,&e,sizeof(e)));
  // Every configured OFF fits even when an older frame is partly transmitted.
  local_tx.reset();reset_driver();uint8_t slow[20]{};assert(local_tx.submit(slow,20));done=false;local_tx.poll(0,300);
  profile_entity_count=32;
  for(unsigned i=0;i<32;++i){profile_entities[i]=ProfileEntity{};profile_entities[i].bool_value=true;}
  output_off();assert(output_failsafe_active&&!local_tx.canSubmit());done=true;
  for(unsigned i=1;local_tx.busy()&&i<100;++i)local_tx.poll(i,300);
  assert(!local_tx.busy()&&accepted.size()==20+32*5);
  for(unsigned i=20;i<accepted.size();i+=5)assert(!memcmp(accepted.data()+i,"OFF\r\n",5));
  std::cout<<"PASS: actual Universal encoding/line endings, failed-command rollback, RW confirmation, bounded admission and all 32 failsafe OFF writes\n";
}
}
int main(){queue_tests();universal::test();}
