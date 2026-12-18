#define main timing_baseline_main
#include "test_wifi_timing.cpp"
#undef main

static Frame request(uint8_t cmd=CMD_DISPLAY_STATUS) {
  Frame f;f.src=ADDR_MASTER;f.dst=0x40;f.seq=37;f.cmd=cmd;return f;
}
static Frame response(const Frame& req) {
  Frame f;f.src=req.dst;f.dst=req.src;f.seq=req.seq;f.cmd=req.cmd|0x80;
  f.len=1;f.payload[0]=STATUS_OK;return f;
}
static void display_get(OfeDisplayWifi& display,const Packet& packet,bool expected) {
  uint8_t raw[PACKET_MAX];const auto n=encode(packet,test_key,raw);assert(n);
  Frame f;assert(display.deliver(raw,n,clock_us,f)==expected);
}
static void order_tests() {
  static_assert(sizeof(FrameOrder)<=12,"Bounded per-peer counter state");
  static_assert(sizeof(ReplyRetry)<=224,"One fixed reply slot, no heap");
  for(uint8_t cmd:{CMD_GET_TELEMETRY,CMD_DISPLAY_STATUS,CMD_DISPLAY_ALARMS,
                   CMD_DISPLAY_MODULE_LIST,CMD_DISPLAY_MODULE_DETAIL,CMD_DISPLAY_DETAIL_PAGE}) {
    MasterDisplayWifi master;OfeDisplayWifi display;Frame received;
    const auto req=request(cmd),resp=response(req);
    assert(master.send(master.peers_[0],DATA,&req));const auto req_wire=sent;
    assert(master.send(master.peers_[0],KEEPALIVE));const auto beat_wire=sent;
    assert(!display.deliver(beat_wire.data(),beat_wire.size(),clock_us,received));
    const auto highest=display.rx_;
    assert(display.deliver(req_wire.data(),req_wire.size(),clock_us,received));
    assert(display.rx_==highest);
    assert(!display.deliver(req_wire.data(),req_wire.size(),clock_us,received));
    assert(display.send(DATA,&resp));const auto delayed=captured();
    assert(display.send(KEEPALIVE));const auto beat=captured();
    assert(!master.deliver(beat,received,clock_us));const auto top=master.peers_[0].rx;
    assert(master.deliver(delayed,received,clock_us));assert(master.peers_[0].rx==top);
    assert(!master.deliver(delayed,received,clock_us));
    // A replay of an old heartbeat must not change timing/availability state.
    assert(!master.deliver(beat,received,clock_us));
  }
  FrameOrder order;
  order.received(40);order.heartbeat(42,100);
  assert(order.accepts(41,42,100,CMD_DISPLAY_STATUS));
  for(uint8_t cmd:{CMD_POWER_SAVE,CMD_DISPLAY_CONFIG,CMD_DISPLAY_EVENT,CMD_FW_BEGIN,
                   CMD_FW_CHUNK,CMD_FW_ABORT,CMD_FW_REBOOT})
    assert(!order.accepts(41,42,100,cmd));
  assert(!order.accepts(0,42,100,CMD_DISPLAY_STATUS));
  assert(!order.accepts(40,42,100,CMD_DISPLAY_STATUS));
  assert(!order.accepts(41,42,1301,CMD_DISPLAY_STATUS));
  assert(order.accepts(41,42,1300,CMD_DISPLAY_STATUS));
  order.heartbeat(45,100);assert(order.accepts(41,45,100,CMD_DISPLAY_STATUS));
  order.heartbeat(46,100);assert(!order.accepts(41,46,100,CMD_DISPLAY_STATUS));
  order.heartbeat(50,100);assert(!order.accepts(41,50,100,CMD_DISPLAY_STATUS));
  order.received(49);assert(!order.accepts(48,50,100,CMD_DISPLAY_STATUS));
  order.reset();assert(!order.accepts(41,42,100,CMD_DISPLAY_STATUS));
  order.received(UINT32_MAX-2);order.heartbeat(UINT32_MAX,UINT32_MAX-50);
  assert(order.accepts(UINT32_MAX-1,UINT32_MAX,30,CMD_GET_TELEMETRY));
  assert(!order.accepts(1,UINT32_MAX,30,CMD_GET_TELEMETRY));
  // Wrong session/UID/mode, bad frames and corrupt HMAC cannot advance state.
  OfeDisplayWifi display;Frame f;auto req=request();
  Packet packet;packet.uid=display.uid_;packet.client=display.client_;packet.server=display.server_;
  packet.mode=AUTOMATIC;packet.counter=1;packet.kind=DATA;setFrame(packet,req);
  auto wrong=packet;++wrong.server;display_get(display,wrong,false);
  wrong=packet;++wrong.client;display_get(display,wrong,false);
  wrong=packet;++wrong.uid;display_get(display,wrong,false);
  wrong=packet;wrong.mode=WIRELESS;display_get(display,wrong,false);
  wrong=packet;wrong.body[1]=0x20;display_get(display,wrong,false);
  wrong=packet;wrong.body[4]=MAX_PAYLOAD;display_get(display,wrong,false);
  uint8_t raw[PACKET_MAX];auto n=encode(packet,test_key,raw);raw[n-1]^=1;
  assert(!display.deliver(raw,n,clock_us,f));
  assert(display.rx_==0);display_get(display,packet,true);
  puts("PASS: heartbeat overtake on both sides, all six live/cache commands, duplicate/stale/write/OTA/session/HMAC rejection, bounded lead/age and timer/counter wrap");
}
static void retry_tests() {
  clock_us=1000000;enqueue_failure=false;
  MasterDisplayWifi master;OfeDisplayWifi display;Frame received;
  auto& peer=master.peers_[0];peer.timing_capable=true;peer.timing_version=2;
  peer.timing_cap_generation=1;master.timing_enabled_=true;display.timing_enabled_=true;
  const auto req=request(),resp=response(req);
  assert(master.send(peer,DATA,&req));assert(captured().kind==TIMED_DATA);
  assert(display.deliver(sent.data(),sent.size(),clock_us,received));
  const auto token=display.timing_token_,successful=datagrams;
  enqueue_failure=true;
  assert(OfeDisplayWifi::sendHook(&display,resp));
  assert(display.reply_retry_.pending()&&display.timing_token_==token&&datagrams==successful);
  const auto first_attempts=send_attempts;
  for(unsigned i=0;i<1000;++i)assert(display.serviceReplyRetry(millis()));
  assert(send_attempts==first_attempts); // never spin/retry before the deadline
  clock_us+=3000;assert(display.serviceReplyRetry(millis()));assert(send_attempts==first_attempts);
  enqueue_failure=false;clock_us+=1000;
  assert(!display.serviceReplyRetry(millis()));
  assert(!display.reply_retry_.pending()&&display.timing_token_==0&&datagrams==successful+1);
  Frame out;uint32_t t,processing,gap;uint8_t version;
  assert(getTimedFrame(captured(),out,t,processing,&gap,&version));
  assert(t==token&&version==2&&processing==4000&&out.seq==req.seq&&out.cmd==resp.cmd);
  assert(master.deliver(captured(),received,clock_us));
  assert(master.timing_stats_[0].rtt.count==1&&master.timing_stats_[0].display.last==4000);
  // Same response, including event payload, is retained without re-running a handler.
  for(unsigned i=0;i<=MAX_PAYLOAD;++i) {
    OfeDisplayWifi d;d.network_origin_=true;auto value=resp;value.len=uint8_t(i);
    for(unsigned j=0;j<i;++j)value.payload[j]=uint8_t(j);
    enqueue_failure=true;assert(OfeDisplayWifi::sendHook(&d,value));
    enqueue_failure=false;clock_us+=4000;assert(!d.serviceReplyRetry(millis()));
    Frame recovered;assert(getFrame(captured(),recovered));
    assert(recovered.len==value.len&&!memcmp(recovered.payload,value.payload,value.len));
  }
  // A persistent failure is limited to the first attempt plus three retries.
  OfeDisplayWifi d;d.network_origin_=true;enqueue_failure=true;
  const auto before=send_attempts;assert(OfeDisplayWifi::sendHook(&d,resp));
  for(unsigned i=0;i<ReplyRetry::MAX_RETRIES;++i) {clock_us+=4000;d.serviceReplyRetry(millis());}
  assert(send_attempts==before+4&&!d.reply_retry_.pending());
  assert(!d.serviceReplyRetry(millis())&&send_attempts==before+4);
  // Expiry, handover and session reset drop the queue without a later stale send.
  assert(OfeDisplayWifi::sendHook(&d,resp));clock_us+=ReplyRetry::TTL_MS*1000;
  const auto expires=send_attempts;assert(!d.serviceReplyRetry(millis()));assert(send_attempts==expires);
  assert(OfeDisplayWifi::sendHook(&d,resp));d.connected_=false;
  assert(!d.serviceReplyRetry(millis()));assert(!d.reply_retry_.pending());
  d.connected_=true;assert(OfeDisplayWifi::sendHook(&d,resp));d.resetSession(false);
  assert(!d.reply_retry_.pending()&&d.rx_==0&&!d.client_&&!d.server_);
  // Timer rollover does not prolong or accelerate a retry.
  ReplyRetry retry;retry.stage(resp,UINT32_MAX-1);
  assert(!retry.due(1)&&retry.due(2)&&!retry.expired(2));
  assert(retry.expired(98));
  enqueue_failure=false;
  puts("PASS: actual display send/retry handlers, retained timing token + event payload, no spin/blocking, bounded retries/age, handover/reset and rollover");
}
int main() {
  assert(timing_baseline_main()==0);
  clock_us=1000;order_tests();retry_tests();
  return 0;
}
