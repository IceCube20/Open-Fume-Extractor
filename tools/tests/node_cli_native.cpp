#include "NodeCliProtocol.h"
#include <assert.h>
#include <stdio.h>
#include <string>
using namespace ofe_node_cli;
static unsigned executions = 0;
static void execute(const char* command,char* out,size_t capacity) {
  ++executions;
  if (!strcmp(command,"long")) {for(size_t i=0;i<capacity-1;++i)out[i]=char('a'+i%26);out[capacity-1]=0;}
  else snprintf(out,capacity,"command=%s\n",command);
}
static size_t request(uint8_t* p,uint32_t id,uint16_t offset,const char* command) {
  p[0]=Version;put32(p+1,id);put16(p+5,offset);const size_t n=strlen(command);memcpy(p+7,command,n);return 7+n;
}
int main() {
  char normalized[MaxCommand+1]={};uint32_t number=0;
  assert(normalize("  HeLP  ",normalized)&&!strcmp(normalized,"help"));
  for(const char* bad:{"","   ","status\nreboot confirm","st\tatus","st\033atus"})assert(!normalize(bad,normalized));
  assert(!normalize(std::string(64,'x').c_str(),normalized));
  assert(normalize(std::string(63,'x').c_str(),normalized));
  assert(parseUnsigned("0x20",254,number,0)&&number==32);
  assert(parseUnsigned("4294967295",UINT32_MAX,number)&&number==UINT32_MAX);
  for(const char* bad:{"","0x","-1","+1","1x"," 1","4294967296"})assert(!parseUnsigned(bad,UINT32_MAX,number,0));
  char small[5];Text text(small,sizeof(small));text.add("abcdef");text.add("bad");assert(!strcmp(small,"abcd"));
  Session session;uint8_t req[80]={},resp[192]={};Page page;
  size_t len=request(req,7,0,"long");
  uint8_t count=session.handle(req,len,100,false,execute,resp);
  assert(count==192&&executions==1&&decode(resp,count,7,0,page)&&page.total==1023&&page.count==182);
  const std::string first(page.text);
  assert(session.handle(req,len,101,false,execute,resp)==192&&executions==1);
  len=request(req,7,0,"status");assert(session.handle(req,len,101,false,execute,resp)==1&&resp[0]==3&&executions==1);
  len=request(req,8,0,"help");assert(session.handle(req,len,101,false,execute,resp)==1&&resp[0]==4);
  std::string full=first;uint16_t offset=182;
  while(offset<1023){len=request(req,7,offset,"");count=session.handle(req,len,110,false,execute,resp);assert(decode(resp,count,7,offset,page));full+=page.text;offset+=page.count;}
  assert(full.size()==1023&&executions==1);
  len=request(req,9,0,"reboot confirm");count=session.handle(req,len,120,false,execute,resp);
  assert(decode(resp,count,9,0,page)&&executions==2);
  session.handle(req,len,121,false,execute,resp);assert(executions==2);
  assert(session.handle(req,len,10120,false,execute,resp)==1&&resp[0]==3&&executions==2);
  len=request(req,10,0,"help");assert(session.handle(req,len,10121,true,execute,resp)==1&&resp[0]==4&&executions==2);
  count=session.handle(req,len,10121,false,execute,resp);assert(decode(resp,count,10,0,page)&&executions==3);
  assert(!decode(resp,count,11,0,page));resp[1]=2;assert(!decode(resp,count,10,0,page));
  len=request(req,11,0,"help");req[8]=0;assert(session.handle(req,len,10122,false,execute,resp)==1&&resp[0]==3);
  len=request(req,0,0,"help");assert(session.handle(req,len,10122,false,execute,resp)==1&&resp[0]==3);
  len=request(req,10,65535,"");assert(session.handle(req,len,10122,false,execute,resp)==1&&resp[0]==3);
  len=request(req,10,1,"help");assert(session.handle(req,len,10122,false,execute,resp)==1&&resp[0]==3);
  assert(session.handle(req,6,10122,false,execute,resp)==1&&resp[0]==2);
  req[0]=2;assert(session.handle(req,7,10122,false,execute,resp)==1&&resp[0]==2);
  uint8_t error[]={1};assert(decode(error,1,1,0,page)&&page.error==Unsupported);
  error[0]=4;assert(decode(error,1,1,0,page)&&page.error==Busy);
  puts("PASS: node CLI limits, validation, paging, replay, busy, expiry and legacy replies");
}
