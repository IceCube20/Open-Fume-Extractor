#include "NodeCliProtocol.h"
#include <cassert>
#include <string>
#include <thread>
#include <memory>
#include <atomic>

// Match the sketch's include order: protocol first, then its status macro.
#define status (status_exchange.selected().value)
#include "OfeDisplayCliRemote.h"
#undef status

using TaskHandle_t = void*;
static thread_local TaskHandle_t current_task = reinterpret_cast<void*>(1);
static TaskHandle_t xTaskGetCurrentTaskHandle() { return current_task; }
#include "OfeDisplayCliCapture.h"

using namespace ofe_node_cli;
static uint8_t call(ofe_display_cli::RemoteSession& session, uint32_t id, const char* command,
                    uint16_t offset, uint32_t now, uint8_t* reply, bool busy=false) {
  uint8_t request[7+MaxCommand] = {Version};
  put32(request+1,id);put16(request+5,offset);
  const size_t n=command?strlen(command):0;
  assert(n<=MaxCommand);
  if(n)memcpy(request+7,command,n);
  return session.handle(request,7+n,now,busy,reply);
}
int main() {
  auto owned=std::make_unique<ofe_display_cli::RemoteSession>();
  auto& session=*owned;
  uint8_t reply[192];
  assert(call(session,1,"help",0,10,reply,true)==1&&reply[0]==4);
  assert(!session.begin());
  assert(call(session,1," HELP ",0,10,reply)==1&&reply[0]==4);
  assert(session.begin()&&!session.begin());
  assert(!strcmp(session.command(),"help"));
  assert(call(session,1,"help",0,11,reply)==1&&reply[0]==4);
  assert(call(session,2,"reboot confirm",0,11,reply)==1&&reply[0]==4);
  std::string expected;
  for(int i=0;i<100;++i)expected+="Render details and full local CLI help with UTF-8: \xC3\xA4\xF0\x9F\x94\xA7\n";
  assert(expected.size()>1024&&expected.size()<ofe_display_cli::Capacity);
  OfeDisplayCliCapture capture;
  assert(!capture.write("not captured"));
  capture.begin(session.output(),ofe_display_cli::Capacity);
  std::thread other([&]{
    current_task=reinterpret_cast<void*>(2);
    assert(!capture.active()&&!capture.write("unrelated GUI log"));
    assert(call(session,1,"help",0,20,reply)==1&&reply[0]==4);
  });
  other.join();
  assert(capture.write(expected.c_str()));
  capture.finish();
  assert(!capture.active());
  session.finish(30);
  assert(call(session,2,"status",0,31,reply)==1&&reply[0]==4);
  assert(call(session,1,"status",0,31,reply)==1&&reply[0]==3);
  uint16_t offset=0;
  std::string joined;
  do {
    const uint8_t n=call(session,1,offset?nullptr:"help",offset,32,reply);
    Page page;
    assert(decode(reply,n,1,offset,page,ofe_display_cli::Capacity,false));
    assert(page.error==Ok&&page.total==expected.size());
    // Every wire chunk is a complete UTF-8 prefix.
    assert(utf8Prefix(page.text,page.count)==page.count);
    joined.append(page.text,page.count);offset+=page.count;
  }while(offset<expected.size());
  assert(joined==expected&&session.deliveredOrExpired(33));
  assert(!session.begin()); // paging/retries did not execute again
  assert(call(session,1,"help",0,10031,reply)==1&&reply[0]==3);
  assert(call(session,2,"reboot confirm",0,10032,reply)==1&&reply[0]==4);
  assert(session.begin());
  capture.begin(session.output(),ofe_display_cli::Capacity);
  const std::string huge(10000,'x');
  capture.write(huge.c_str());capture.finish();session.finish(10033);
  assert(strlen(session.output())==ofe_display_cli::Capacity-1);
  assert(strstr(session.output(),"[Output truncated]"));
  assert(!session.deliveredOrExpired(10034)&&session.deliveredOrExpired(20033));
  // A new id can recover an abandoned response, including across tick rollover.
  assert(call(session,3,"render",0,0xFFFFFF00U,reply)==1&&reply[0]==4);
  assert(session.begin());
  strcpy(session.output(),"render 4\n");session.finish(0xFFFFFF00U);
  assert(!session.deliveredOrExpired(0x100U));
  assert(call(session,3,"render",0,0x100U,reply)>Header);
  assert(session.deliveredOrExpired(0x100U));
  assert(call(session,4,"render 4",0,0x101U,reply)==1&&reply[0]==4);
  assert(session.begin()); // exactly once despite first-page polling
  strcpy(session.output(),"Restart scheduled\n");session.finish(0x102U);
  assert(call(session,4,nullptr,8191,0x103U,reply)==1&&reply[0]==3);
  assert(call(session,4,"render 4",0,0x104U,reply)>Header);
  assert(!session.begin());
  puts("PASS: deferred display CLI, no execution on transport, task-local capture, 8 KiB UTF-8 paging, duplicate/reboot safety, expiry and rollover");
}
