#include <atomic>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>
#include "Rs485LengthCapture.h"
using namespace jbc_rs485;
struct Text {
  std::string value;
  void operator+=(const char* s){value+=s;}
  void operator+=(char c){value+=c;}
  template<class N,std::enable_if_t<std::is_integral_v<N>&&!std::is_same_v<N,char>,int> =0>
  void operator+=(N n){value+=std::to_string(n);}
};
static std::string json(const Rs485LengthCapture& capture,bool details,uint32_t after){
  Text text;text+='{' ;capture.appendJson(text,details,after);text+='}';
  text.value.erase(1,1);return text.value;
}
static void emit(const char* label,const Rs485LengthCapture& c,bool details,uint32_t after){
  std::cout<<"{\"case\":\""<<label<<"\",\"value\":"<<json(c,details,after)<<"}\n";
}
static std::vector<uint8_t> body(uint8_t declared,size_t payload){
  std::vector<uint8_t> data={1,1,0x50,0x7e,0x43,declared};
  data.insert(data.end(),payload,0x7d);
  uint16_t crc=crc16_modbus(data.data(),data.size());
  data.push_back(uint8_t(crc));data.push_back(uint8_t(crc>>8));return data;
}
static bool feed(Parser& parser,const std::vector<uint8_t>& data,Frame& out){
  bool accepted=parser.input(SOF,out);
  for(auto byte:data){
    if(byte==SOF||byte==ESC){parser.input(ESC,out);byte=byte==SOF?ESC_SOF:ESC_ESC;}
    accepted|=parser.input(byte,out);
  }
  return parser.input(SOF,out)||accepted;
}
static uint32_t clock_ms=1000;
static void observe(void* context,const LengthErrorSnapshot& d,const uint8_t* bytes,size_t size){
  static_cast<Rs485LengthCapture*>(context)->observe(d,bytes,size,clock_ms++);
}
using String=std::string;
static uint32_t observed_after=123;
static bool observed_include=false;
static struct Web {
  bool present=false;std::string value;int status=0;
  bool hasArg(const char*){return present;}
  String arg(const char*){return value;}
  void send(int code,const char*,const char*){status=code;}
} web;
#include "web-cursor.inc.h"
int main(){
  web_handle_diagnostics_state();assert(!observed_include&&observed_after==0&&!web.status);
  web.present=true;
  for(auto value:{"0","123","000123","4294967295"}){
    web.value=value;web.status=0;web_handle_diagnostics_state();
    assert(!web.status&&observed_include&&observed_after==static_cast<uint32_t>(strtoull(value,nullptr,10)));
  }
  for(auto value:{"","-1","+1"," 1","1 ","1x","4294967296","1844674407370955161600000"}){
    web.value=value;web.status=0;observed_after=77;web_handle_diagnostics_state();
    assert(web.status==400&&observed_after==77);
  }
  static_assert(sizeof(Rs485LengthCapture)<4096,"MCU history must stay bounded");
  Rs485LengthCapture capture;
  Parser parser;Frame out;out.src=0x42;
  parser.setLengthErrorCallback(&capture,observe);
  assert(!feed(parser,body(9,7),out));
  assert(out.src==0x42&&parser.stats().bad_length==1);
  Rs485LengthCapture::Record saved;
  assert(capture.read(1,saved));
  assert(saved.detail.actual_length==15&&saved.detail.expected_length==17);
  assert(saved.raw_length==15&&saved.raw[3]==0x7e&&saved.raw[6]==0x7d);
  assert(saved.actual_crc_valid&&!saved.truncated&&saved.observed_ms==1000);
  emit("one",capture,true,0);
  assert(feed(parser,body(7,7),out));
  auto corrupt=body(7,7);corrupt.back()^=1;assert(!feed(parser,corrupt,out));
  assert(!feed(parser,{1,1,0x50,2,0x43,0,0},out));
  auto version=body(0,0);version[0]=2;assert(!feed(parser,version,out));
  assert(capture.window().sequence==1);
  Rs485LengthCapture::Record retained;
  assert(capture.read(1,retained)&&memcmp(saved.raw,retained.raw,saved.raw_length)==0);
  for(unsigned n=0;n<19;++n)assert(!feed(parser,body(0,143),out));
  assert(capture.window().sequence==20&&capture.window().count==8);
  assert(!capture.read(1,retained)&&!capture.read(21,retained));
  emit("overflow",capture,true,0);emit("after19",capture,true,19);
  emit("metadata",capture,false,0);emit("badcursor",capture,true,21);
  parser.setLengthErrorCallback(nullptr,nullptr);
  assert(!feed(parser,body(9,7),out));assert(capture.window().sequence==20);

  Rs485LengthCapture wrap(0xfffffffeU);
  auto raw=body(9,7);LengthErrorSnapshot detail;
  detail.actual_length=uint16_t(raw.size());detail.expected_length=17;memcpy(detail.header,raw.data(),6);
  wrap.observe(detail,raw.data(),raw.size(),0xffffffffU);wrap.observe(detail,raw.data(),raw.size(),0);
  assert(wrap.read(0xffffffffU,retained)&&wrap.read(0,retained));
  emit("wrap",wrap,true,0xfffffffeU);

  Rs485LengthCapture truncated;
  raw.resize(Rs485LengthCapture::BYTE_LIMIT+20,0x11);detail.actual_length=uint16_t(raw.size());
  truncated.observe(detail,raw.data(),raw.size(),22);
  assert(truncated.read(1,retained)&&retained.truncated&&!retained.actual_crc_valid);
  assert(retained.raw_length==Rs485LengthCapture::BYTE_LIMIT);
  emit("truncated",truncated,true,0);
  truncated.observe(detail,nullptr,raw.size(),23);truncated.observe(detail,raw.data(),7,24);
  assert(truncated.window().sequence==1);

  Rs485LengthCapture concurrent;std::atomic<bool> done{false};
  std::thread writer([&]{
    Parser producer;Frame unused;producer.setLengthErrorCallback(&concurrent,observe);
    for(unsigned n=0;n<10000;++n)assert(!feed(producer,body(9,7),unused));
    done.store(true);
  });
  while(!done.load()){
    auto w=concurrent.window();
    if(concurrent.read(w.sequence,retained)){
      assert(retained.actual_crc_valid&&retained.raw_length==15);
      assert(memcmp(retained.detail.header,retained.raw,6)==0);
    }
    assert(json(concurrent,true,w.sequence-8).find("ofe_length_capture")!=std::string::npos);
  }
  writer.join();assert(concurrent.window().sequence==10000);
  std::cerr<<"PASS: actual HTTP cursor parsing, parser observer, unchanged rejection/CRC paths, owned bytes, bounded ring, cursor loss, sequence/time wrap, truncation and concurrent snapshots\n";
}
