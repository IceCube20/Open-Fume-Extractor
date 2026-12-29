#include <cassert>
#include <cstdio>
#include <vector>
#include <random>
#include <algorithm>
#include <memory>
#include "UidDiscoverySearch.h"
#include "node-policy.inc.h"
using namespace jbc_rs485;

class MemoryStream : public Stream {
public:
  std::vector<uint8_t> rx, tx;
  size_t position = 0;
  size_t write(uint8_t b) override { tx.push_back(b); return 1; }
  size_t write(const uint8_t* b, size_t n) override { tx.insert(tx.end(), b, b+n); return n; }
  int available() override { return int(rx.size()-position); }
  int read() override { return available() ? rx[position++] : -1; }
  void flush() override {}
  void inject(const Frame& f) { MemoryStream encoded; Link sender(encoded); sender.sendPhysical(f); rx.insert(rx.end(),encoded.tx.begin(),encoded.tx.end()); }
};
static Frame decode(const std::vector<uint8_t>& wire) {
  Parser parser; Frame out; unsigned valid=0;
  for(auto b:wire)if(parser.input(b,out))++valid;
  assert(valid==1 && parser.stats().bad_length==0 && parser.stats().crc_errors==0); return out;
}
static Frame response(uint64_t uid, uint8_t seq, uint8_t addr=0x50) {
  Frame r;r.dst=ADDR_MASTER;r.src=addr;r.seq=seq;r.cmd=CMD_DISCOVER_MODULES|0x80;r.len=18;
  r.payload[0]=STATUS_OK;r.payload[1]=MODULE_UNIVERSAL_RS232;put_u64_le(r.payload+2,uid);
  r.payload[10]=addr;r.payload[11]=1;r.payload[12]=0;r.payload[13]=83;put_u32_le(r.payload+14,CAP_FW_UPDATE);
  return r;
}
static Frame query(uint32_t session, uint8_t seq=77, uint8_t bits=0, uint64_t prefix=0) {
  Frame r;r.dst=ADDR_BROADCAST;r.src=ADDR_MASTER;r.cmd=CMD_DISCOVER_UID;r.seq=seq;r.len=16;
  r.payload[0]=1;r.payload[1]=1;put_u32_le(r.payload+2,session);r.payload[6]=bits;
  put_u64_le(r.payload+7,prefix);r.payload[15]=229;return r;
}
static Frame ack(uint64_t uid,uint32_t session) { Frame r;UidDiscoverySearch<32>::makeAck(r,session,uid,1);return r; }
static bool networkSend(void* context,const Frame&) { ++*static_cast<unsigned*>(context);return true; }
static bool rejectSerial(void*,const Frame&) {return false;}

static Frame joinQuery(uint32_t session, uint8_t seq=77, uint8_t bits=0, uint64_t prefix=0) {
  Frame q=query(session,seq,bits,prefix);
  q.len=17;q.payload[0]=2;q.payload[16]=UID_DISCOVERY_JOIN_WINDOW_MS;
  return q;
}

static void grants() {
  constexpr uint64_t uid=0x500088EE45DF948CULL;
  MemoryStream stream;Link node(stream);node.enableUidDiscovery(uid);Frame out;
  node.send(response(uid,0));node.sendPhysical(response(uid,0));
  auto direct=response(uid,0);direct.cmd=CMD_DISCOVER_UID|0x80;node.send(direct);
  assert(stream.tx.empty()&&node.stats().tx_frames==0); // cold boot cannot transmit a JOIN
  auto q=joinQuery(101);
  stream.inject(q);assert(node.poll(out)&&out.cmd==CMD_DISCOVER_MODULES&&out.len==2);
  assert(out.payload[1]==UID_DISCOVERY_JOIN_WINDOW_MS);
  test_clock_us+=56000;node.send(response(uid,q.seq));
  assert(decode(stream.tx).cmd==(CMD_DISCOVER_UID|0x80));stream.tx.clear();
  node.send(response(uid,q.seq));assert(stream.tx.empty()); // one reply per grant
  stream.inject(q);assert(node.poll(out));test_clock_us+=57000;
  node.send(response(uid,q.seq));assert(stream.tx.empty());
  // A new MCU transaction closes the grant even before the deadline.
  stream.inject(q);assert(node.poll(out));
  Frame next;next.src=ADDR_MASTER;next.dst=0x12;next.seq=91;next.cmd=CMD_GET_TELEMETRY;
  stream.inject(next);assert(node.poll(out));node.send(response(uid,q.seq));assert(stream.tx.empty());
  // Only discovery is gated. Ordinary replies still use their normal send path.
  auto telemetry=response(uid,91);telemetry.cmd=CMD_GET_TELEMETRY|0x80;
  node.send(telemetry);assert(decode(stream.tx).cmd==telemetry.cmd);stream.tx.clear();
  // Legacy grants also expire and cannot survive another MCU request.
  q.cmd=CMD_DISCOVER_MODULES;q.len=1;stream.inject(q);assert(node.poll(out));
  test_clock_us+=421000;node.send(response(uid,q.seq));assert(stream.tx.empty());
  stream.inject(q);assert(node.poll(out));stream.inject(next);assert(node.poll(out));
  node.send(response(uid,q.seq));assert(stream.tx.empty());
  // A serial discovery response must not be rerouted over an active WiFi session.
  unsigned routed=0;node.setTransportHooks(&routed,networkSend,nullptr,nullptr);
  stream.inject(q);assert(node.poll(out));node.send(response(uid,q.seq));
  assert(!routed&&decode(stream.tx).cmd==(CMD_DISCOVER_MODULES|0x80));stream.tx.clear();
  node.setTransportHooks(nullptr,nullptr,nullptr,nullptr);
  for(unsigned budget=0;budget<256;++budget) {
    q=joinQuery(102);q.payload[16]=uint8_t(budget);stream.inject(q);
    assert(node.poll(out)==(budget==UID_DISCOVERY_JOIN_WINDOW_MS));
  }
  test_clock_us=uint64_t(0xfffffff0u)*1000;
  q=joinQuery(103);stream.inject(q);assert(node.poll(out));test_clock_us+=57000;
  node.send(response(uid,q.seq));assert(stream.tx.empty());
  std::puts("PASS: no unsolicited/duplicate/expired discovery TX; V2 56ms deadline, legacy grant expiry, next-MCU-frame revocation, wired ownership and wrap");
}

static void transport() {
  constexpr uint64_t uid=0x500088EE45DF948CULL;
  MemoryStream stream;Link module(stream);module.enableUidDiscovery(uid);Frame out;
  auto q=query(1);stream.inject(q);assert(module.poll(out));
  assert(out.cmd==CMD_DISCOVER_MODULES&&out.len==1&&out.payload[0]==229&&out.seq==77);
  unsigned routed=0;module.setTransportHooks(&routed,networkSend,nullptr,nullptr);
  module.send(response(uid,q.seq));assert(!routed);
  auto decoded=decode(stream.tx);assert(decoded.cmd==(CMD_DISCOVER_UID|0x80)&&get_u64_le(decoded.payload+2)==uid);
  stream.tx.clear();module.setTransportHooks(nullptr,nullptr,nullptr,nullptr);
  stream.inject(ack(uid,1));assert(!module.poll(out));assert(module.uidDiscoveryAcknowledged());
  stream.inject(q);assert(!module.poll(out));assert(stream.tx.empty());
  Frame fallback;fallback.dst=ADDR_BROADCAST;fallback.src=ADDR_MASTER;
  fallback.cmd=CMD_DISCOVER_MODULES;fallback.seq=31;fallback.len=6;
  fallback.payload[0]=1;fallback.payload[1]=UID_DISCOVERY_LEGACY_MARKER;put_u32_le(fallback.payload+2,1);
  stream.inject(fallback);assert(!module.poll(out));
  put_u32_le(fallback.payload+2,99);stream.inject(fallback);assert(module.poll(out)&&out.cmd==CMD_DISCOVER_MODULES);
  fallback.len=1;stream.inject(fallback);assert(module.poll(out)); // Old MCU always works.
  // ACKs for another UID must not silence a new device at the same address.
  stream.inject(ack(uid^1,2));assert(!module.poll(out));
  q=query(2,88);stream.inject(q);assert(module.poll(out));
  stream.inject(ack(uid,2));assert(!module.poll(out));module.send(response(uid,88));assert(stream.tx.empty());
  // Search session changes undo only temporary suppression; expiry is wrap-safe.
  test_clock_us=uint64_t(0xfffffff0u)*1000;
  q=query(3,99);stream.inject(q);assert(module.poll(out));test_clock_us+=421000;
  module.send(response(uid,99));assert(stream.tx.empty());
  q=query(4,100);stream.inject(q);assert(module.poll(out));test_clock_us+=420000;
  module.send(response(uid,100));assert(decode(stream.tx).cmd==(CMD_DISCOVER_UID|0x80));stream.tx.clear();
  // Legacy discovery remains unchanged, including a reused sequence number.
  q=query(5,101);stream.inject(q);assert(module.poll(out));
  q.cmd=CMD_DISCOVER_MODULES;q.len=1;q.payload[0]=4;stream.inject(q);assert(module.poll(out));
  module.send(response(uid,101));assert(decode(stream.tx).cmd==(CMD_DISCOVER_MODULES|0x80));stream.tx.clear();
  // Prefix comparison includes all 64 bits, canonical masks and CRC parsing.
  for(unsigned bit=0;bit<=64;++bit) {
    auto mask=bit==64?UINT64_MAX:(uint64_t(1)<<bit)-1;
    q=query(6,102,uint8_t(bit),uid&mask);stream.inject(q);assert(module.poll(out));
    if(bit){q=query(6,103,uint8_t(bit),(uid&mask)^1);stream.inject(q);assert(!module.poll(out));}
  }
  q=query(6,103,0,1);stream.inject(q);assert(!module.poll(out));
  q=query(6,103,65);stream.inject(q);assert(!module.poll(out));
  q=query(0,103);stream.inject(q);assert(!module.poll(out));
  for(unsigned len=0;len<=MAX_PAYLOAD;++len) {
    q=query(7,104);q.len=uint8_t(len);if(len>16)memset(q.payload+16,0,len-16);
    stream.inject(q);const bool result=module.poll(out);assert(result==(len==16));
  }
  q=query(8);q.src=0x20;stream.inject(q);assert(!module.poll(out));
  q=query(8);q.dst=0x50;stream.inject(q);assert(!module.poll(out));
  q=query(8);module.setTransportHooks(nullptr,nullptr,nullptr,rejectSerial);stream.inject(q);assert(!module.poll(out));
  // MCU links do not opt in and must see the real command, never normalization.
  MemoryStream plain;Link host(plain);plain.inject(query(8));assert(host.poll(out)&&out.cmd==CMD_DISCOVER_UID);
}

static void searchTests() {
  std::mt19937_64 random(0x261274);
  for(unsigned trial=0;trial<100;++trial) {
    UidDiscoverySearch<32> search;search.begin(trial+1);
    std::vector<uint64_t> uids;
    for(unsigned n=0;n<32;++n)uids.push_back(random()|1ULL<<63);
    std::vector<bool> suppressed(32,false);
    unsigned windows=0;uint8_t seq=1;Frame request;
    while(search.active()) {
      assert(++windows<600);
      if(search.nextAck(request,seq++)) {
        for(unsigned n=0;n<32;++n)if(uids[n]==get_u64_le(request.payload+6))suppressed[n]=true;
        continue;
      }
      if(!search.nextQuery(request,seq++))break;
      const auto bits=request.payload[6];const auto mask=bits==64?UINT64_MAX:(uint64_t(1)<<bits)-1;
      std::vector<unsigned> matching;
      for(unsigned n=0;n<32;++n)if(!suppressed[n]&&(uids[n]&mask)==get_u64_le(request.payload+7))matching.push_back(n);
      // Worst-case test: all replies in a group collide until isolated.
      if(matching.size()==1){auto r=response(uids[matching[0]],request.seq);r.cmd=CMD_DISCOVER_UID|0x80;assert(search.observe(r));}
      search.completeWindow(matching.size()>1);
    }
    assert(search.count()<=32);
    assert(!search.limited()&&search.count()==32);
  }
  // Every bit, including bit 63, must be usable to split two very similar UIDs.
  UidDiscoverySearch<32> deep;deep.begin(9);Frame req;
  for(unsigned n=0;n<256&&deep.active();++n){assert(deep.nextQuery(req,uint8_t(n+1)));deep.completeWindow(true);}
  assert(!deep.nextQuery(req,1)&&deep.limited());
  UidDiscoverySearch<1> one;one.begin(7);assert(one.nextQuery(req,55));
  auto r=response(42,55);r.cmd=CMD_DISCOVER_UID|0x80;assert(one.observe(r));
  r.seq++;assert(!one.observe(r));r.seq--;r.src++;assert(!one.observe(r));r.src--;
  put_u64_le(r.payload+2,43);assert(!one.observe(r)&&one.limited());one.completeWindow(false);
  assert(one.nextAck(req,56)&&get_u64_le(req.payload+6)==42);
  one.cancel();assert(!one.active());
  UidDiscoverySearch<32> quiet;quiet.begin(8);
  assert(quiet.nextQuery(req,1));quiet.completeWindow(false);
  assert(quiet.nextQuery(req,2));quiet.completeWindow(false);assert(!quiet.active());
  quiet.begin(8,true);assert(quiet.nextQuery(req,1)&&req.payload[0]==2&&req.len==17);
  quiet.completeWindow(false);assert(!quiet.active()); // idle join costs one short window
  // Two UIDs identical in their lowest 63 bits must still be separable.
  UidDiscoverySearch<32> similar;similar.begin(10);
  const uint64_t ids[]={1,0x8000000000000001ULL};bool done[]={false,false};uint8_t seq=1;
  unsigned attempts=0;
  while(similar.active()) {
    assert(++attempts<600);
    if(similar.nextAck(req,seq)) {
      ++seq;for(unsigned i=0;i<2;++i)if(ids[i]==get_u64_le(req.payload+6))done[i]=true;continue;
    }
    if(!similar.nextQuery(req,seq++))break;
    const uint8_t bits=req.payload[6];const auto mask=bits==64?UINT64_MAX:(uint64_t(1)<<bits)-1;
    unsigned matches=0,index=0;
    for(unsigned i=0;i<2;++i)if(!done[i]&&(ids[i]&mask)==get_u64_le(req.payload+7)){++matches;index=i;}
    if(matches==1){auto reply=response(ids[index],req.seq);reply.cmd=CMD_DISCOVER_UID|0x80;assert(similar.observe(reply));}
    similar.completeWindow(matches>1);
  }
  assert(similar.count()==2&&!similar.limited());
}

#include "module-fixtures.inc.h"
static void collisionReplay() {
  module0::identity_uid=0x10009CF745DF948CULL;module0::module_addr=0x10;
  module5::identity_uid=0x500088EE45DF948CULL;
  module0::bus.enableUidDiscovery(module0::module_uid());
  auto normalized=query(713,229);normalized.cmd=CMD_DISCOVER_MODULES;
  normalized.len=1;normalized.payload[0]=229;
  assert(module0::discover_delay_ms(normalized)==107);
  assert(module5::discover_delay_ms(normalized)==107);
  struct Peer {MemoryStream* stream;Link* bus;uint32_t(*delay)(const Frame&);void(*reply)(uint8_t,uint8_t);};
  Peer peers[]={{&module0::stream,&module0::bus,module0::discover_delay_ms,module0::send_discover_response},
                {&module5::stream,&module5::bus,module5::discover_delay_ms,module5::send_discover_response}};
  UidDiscoverySearch<32> search;search.begin(713);
  Frame req;uint8_t seq=229;unsigned collisions=0,steps=0;
  while(search.active()) {
    assert(++steps<300);
    if(search.nextAck(req,seq)) {
      ++seq;
      for(auto& peer:peers){peer.stream->inject(req);Frame out;assert(!peer.bus->poll(out));}
      continue;
    }
    if(!search.nextQuery(req,seq++))break;
    std::vector<Frame> replies;std::vector<uint32_t> delays;
    for(auto& peer:peers) {
      peer.stream->tx.clear();peer.stream->inject(req);Frame out;
      if(!peer.bus->poll(out))continue;
      delays.push_back(peer.delay(out));peer.reply(ADDR_MASTER,out.seq);
      replies.push_back(decode(peer.stream->tx));
    }
    const bool collision=delays.size()==2&&delays[0]==delays[1];
    if(collision)++collisions;
    else for(const auto& reply:replies)assert(search.observe(reply));
    search.completeWindow(collision);
  }
  assert(collisions>=1&&search.count()==2&&!search.limited());
  std::puts("PASS: production FAE/Universal slot-229 collision at 107 ms; actual Link/reply/prefix/ACK path discovers both UIDs");
}

static void shortWindowPopulation() {
  struct Peer {
    MemoryStream stream;Link bus{stream};uint64_t uid;
    explicit Peer(uint64_t identity):uid(identity){bus.enableUidDiscovery(uid);}
  };
  std::vector<std::unique_ptr<Peer>> peers;
  std::mt19937_64 random(0x500064);
  for(unsigned i=0;i<32;++i)peers.push_back(std::make_unique<Peer>(random()|1ULL<<63));
  UidDiscoverySearch<32> search;search.begin(901,true);
  Frame request;uint8_t seq=1;unsigned steps=0,collisions=0;
  while(search.active()) {
    assert(++steps<600);
    if(search.nextAck(request,seq++)) {
      for(auto& peer:peers){peer->stream.inject(request);Frame out;assert(!peer->bus.poll(out));}
      continue;
    }
    if(!search.nextQuery(request,seq++))break;
    const uint64_t start=test_clock_us;
    struct Planned {Peer* peer;uint32_t due;uint8_t seq;};std::vector<Planned> plan;
    for(auto& peer:peers) {
      peer->stream.tx.clear();peer->stream.inject(request);Frame normalized;
      if(peer->bus.poll(normalized)) {
        const auto mixed=uint32_t(peer->uid)^uint32_t(peer->uid>>32)^uint32_t(normalized.payload[0])*0x85EBCA6BU;
        plan.push_back({peer.get(),ofe_discovery::responseDelayMs(mixed,normalized),normalized.seq});
      }
    }
    std::sort(plan.begin(),plan.end(),[](const auto& a,const auto& b){return a.due<b.due;});
    bool collision=false;
    for(size_t i=0;i<plan.size();++i) {
      auto& item=plan[i];test_clock_us=start+uint64_t(item.due)*1000;
      item.peer->bus.send(response(item.peer->uid,item.seq));
      const auto reply=decode(item.peer->stream.tx);
      const bool overlaps=(i&&item.due-plan[i-1].due<3)||
        (i+1<plan.size()&&plan[i+1].due-item.due<3);
      if(overlaps)collision=true;else assert(search.observe(reply));
    }
    if(collision)++collisions;
    test_clock_us=start+uint64_t(UID_DISCOVERY_JOIN_WINDOW_MS)*1000;
    search.completeWindow(collision);
    test_clock_us+=50000; // ordinary bus work can run between windows
  }
  assert(search.count()==32&&!search.limited()&&collisions>0);
  std::puts("PASS: 32 quiet peers discovered via actual short grants/Link/ACK/prefix search, including overlapping 3ms slots");
}
static uint32_t millis(){return uint32_t(test_clock_us/1000);}
static uint32_t esp_random(){return 0x261274;}
struct SerialStub {unsigned messages=0;void println(const char*){++messages;}} Serial;
static bool bus_locked=true;
struct SchedulerBusLock {bool locked;SchedulerBusLock(void*,int):locked(bus_locked){}};
struct ModuleRecord {uint64_t uid;uint8_t type,addr;};
struct Registry {
  std::vector<ModuleRecord> records;
  uint8_t count()const{return uint8_t(records.size());}
  const ModuleRecord& at(uint8_t i){return records.at(i);}
};
struct WifiStub {bool active(uint8_t addr){return addr==0x40;}} master_display_wifi;
#define HOTPLUG_DISCOVERY_INTERVAL_MS 120000UL
#define HOTPLUG_JOIN_INTERVAL_MS 5000UL
#define HOTPLUG_DISCOVERY_WINDOW_MS 450UL
class MasterScheduler {
public:
  MemoryStream stream;Link link_{stream};void* bus_mutex_=nullptr;
  Registry registry_;
  UidDiscoverySearch<32> uid_discovery_;
  uint32_t last_hotplug_discovery_ms_=0,hotplug_discovery_window_until_ms_=0;
  uint32_t last_legacy_hotplug_scan_ms_=0;
  uint32_t uid_discovery_next_ms_=0,uid_discovery_errors_=0;
  uint8_t uid_discovery_known_index_=0,seq_=1;
  bool uid_discovery_running_=false,pending_hotplug_scan_=false;
  unsigned scans=0,transmits=0;
  static uint32_t discoveryErrorCount(const BusStats& s){return s.crc_errors+s.bad_length+s.bad_version+s.escape_errors+s.overflow_errors+s.short_frames;}
  void busDiagRecordTx(const Frame&){++transmits;}
  void startScanJob(bool address,bool prune,bool missing){assert(!address&&!prune&&missing);uid_discovery_.cancel();uid_discovery_running_=false;++scans;}
  void reserveDiscoveryWindow();void reserveJoinWindow();void pollHotplugDiscovery();
};
#include "scheduler-methods.inc.h"
static void coordinator() {
  test_clock_us=120000000;MasterScheduler s;
  s.registry_.records={{0x500088EE45DF948CULL,MODULE_UNIVERSAL_RS232,0x50},{42,MODULE_DISPLAY,0x40}};
  bus_locked=false;s.pollHotplugDiscovery();assert(!s.transmits&&!s.uid_discovery_running_);bus_locked=true;
  s.pollHotplugDiscovery();assert(s.transmits==1&&s.uid_discovery_running_);
  auto sent=decode(s.stream.tx);assert(sent.payload[1]==0&&get_u64_le(sent.payload+6)==s.registry_.at(0).uid);s.stream.tx.clear();
  s.pollHotplugDiscovery();assert(!s.stream.tx.size()); // WiFi peer is not on physical search.
  s.pollHotplugDiscovery();assert(s.uid_discovery_.waiting());
  sent=decode(s.stream.tx);assert(sent.cmd==CMD_DISCOVER_UID&&sent.payload[1]==1&&sent.payload[0]==2&&sent.len==17);s.stream.tx.clear();
  test_clock_us+=64000;s.pollHotplugDiscovery();assert(!s.uid_discovery_.waiting()&&s.stream.tx.empty());
  test_clock_us+=49000;s.pollHotplugDiscovery();assert(s.stream.tx.empty());
  test_clock_us+=1000;s.pollHotplugDiscovery();
  assert(s.scans==1&&!s.uid_discovery_running_&&s.stream.tx.empty());
  test_clock_us+=1000000;s.pollHotplugDiscovery();assert(s.scans==1&&!s.uid_discovery_running_);
  // Frequent idle join checks must not cause a 96-address legacy scan every time.
  test_clock_us+=4000000;s.pollHotplugDiscovery();assert(s.uid_discovery_running_);
  s.stream.tx.clear();s.pollHotplugDiscovery();s.pollHotplugDiscovery();
  test_clock_us+=64000;s.pollHotplugDiscovery();test_clock_us+=50000;s.pollHotplugDiscovery();
  assert(s.scans==1&&!s.uid_discovery_running_);
  // Session timing and inter-window spacing remain valid over millis wrap.
  test_clock_us=uint64_t(0xffffff00u)*1000;MasterScheduler wrap;
  wrap.last_hotplug_discovery_ms_=millis()-5000;wrap.pollHotplugDiscovery();
  assert(wrap.uid_discovery_.waiting()&&wrap.hotplug_discovery_window_until_ms_!=0);
  test_clock_us+=64000;wrap.pollHotplugDiscovery();test_clock_us+=50000;wrap.pollHotplugDiscovery();
  assert(!wrap.uid_discovery_running_&&!wrap.uid_discovery_.waiting());
}
int main() {
  transport();grants();searchTests();testModuleReplies();collisionReplay();shortWindowPopulation();coordinator();
  std::puts("PASS: real physical UID protocol, CRC/wire translation, 64-bit prefixes, exact ACK suppression, sessions/expiry/wrap, legacy discovery, invalid inputs, route separation, bounded tree/noise and actual module reply builders");
}
