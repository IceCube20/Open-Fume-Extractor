#include "MasterDisplayWifi.h"
#include "MasterNetworkInterface.h"
#include <Preferences.h>
#include <WiFi.h>
#include <errno.h>
using namespace ofe_wifi;
MasterDisplayWifi master_display_wifi;

bool MasterDisplayWifi::begin(Link& link, ModuleRegistry& registry, ConfigProvider provider) {
  Preferences prefs;
  if (!prefs.begin("display-link", false)) return false;
  bool ok=prefs.getBytesLength("root") == sizeof(root_) && prefs.getBytes("root",root_,sizeof(root_)) == sizeof(root_);
  if (!ok && !prefs.isKey("root")) {
    esp_fill_random(root_,sizeof(root_));
    ok=prefs.putBytes("root",root_,sizeof(root_)) == sizeof(root_);
  }
  prefs.end();
  ready_=ok && nonzero(root_,sizeof(root_));
  if (!ready_) return false;
  registry_=&registry; provider_=provider;
  link.setTransportHooks(this,routeHook,pollHook,nullptr);
  return true;
}
bool MasterDisplayWifi::derive(uint64_t uid, uint8_t key[16]) const {
  uint8_t input[16]={ 'O','F','E','-','D','S','P','1' }, digest[32];
  put_u64_le(input+8,uid);
  if (!ready_ || (uid >> 60) != 4 || !mac(root_,input,sizeof(input),digest)) return false;
  memcpy(key,digest,16); return true;
}
bool MasterDisplayWifi::keyText(uint64_t uid, char out[33]) const {
  uint8_t key[16]; if (!derive(uid,key)) return false; hex(key,16,out); return true;
}
bool MasterDisplayWifi::rootText(char out[33]) const {
  if (!ready_) return false; hex(root_,sizeof(root_),out); return true;
}
bool MasterDisplayWifi::restoreRoot(const char* text) {
  uint8_t root[16]; if (!unhex(text,root,16) || !nonzero(root,16)) return false;
  Preferences p; if (!p.begin("display-link",false)) return false;
  bool ok=p.putBytes("root",root,16)==16; p.end();
  // Restore is applied by the existing restore/reboot flow, never mid-session.
  return ok;
}
MasterDisplayWifi::Peer* MasterDisplayWifi::peer(uint8_t addr) {
  for (auto& p:peers_) if (p.uid && p.addr==addr) return &p;
  return nullptr;
}
bool MasterDisplayWifi::active(uint8_t addr) const {
  if (addr<0x40 || addr>0x4f) return false;
  const uint32_t seen=published_seen_[addr-0x40].load(std::memory_order_relaxed);
  return seen && (uint32_t)(millis()-seen)<5000;
}
void MasterDisplayWifi::publish(const Peer& p) {
  if (p.addr>=0x40 && p.addr<=0x4f)
    published_seen_[p.addr-0x40].store(p.connected ? p.seen : 0,std::memory_order_relaxed);
}
bool MasterDisplayWifi::provisioningDue(uint8_t addr) {
  if (!ready_ || addr<0x40 || addr>0x4f || active(addr)) return false;
  uint32_t& last=provision_ms_[addr-0x40];
  if (last && (uint32_t)(millis()-last)<10000) return false;
  last=millis(); return true;
}
bool MasterDisplayWifi::configuration(uint8_t addr, Config& config) const {
  const auto* rec=registry_ ? registry_->find(addr) : nullptr;
  if (!rec || rec->type!=MODULE_DISPLAY || !provider_) return false;
  provider_(config);
  return derive(rec->uid,config.key) && configured(config);
}
bool MasterDisplayWifi::probeDue(uint8_t addr) {
  Peer* p=peer(addr);
  if (!p || !active(addr) || p->mode!=AUTOMATIC || (uint32_t)(millis()-p->probe_ms)<2000) return false;
  p->probe_ms=millis(); return true;
}
void MasterDisplayWifi::probeResult(uint8_t addr, bool ok) {
  Peer* p=peer(addr); if (!p) return;
  p->wired_probes=ok ? p->wired_probes+1 : 0;
  if (p->wired_probes>=2) {
    // LEAVE is only advisory. The first addressed serial status frame is the
    // authoritative switchover, so a lost datagram cannot strand the display.
    send(*p,LEAVE); p->connected=false; publish(*p);
  }
}
bool MasterDisplayWifi::send(Peer& p, uint8_t kind, const Frame* frame) {
  if (p.tx==UINT32_MAX) { p.connected=false; publish(p); return false; }
  Packet packet; packet.kind=kind; packet.mode=p.mode; packet.uid=p.uid;
  packet.client=p.client; packet.server=p.server; packet.counter=++p.tx;
  if (frame) setFrame(packet,*frame);
  if (kind==KEEPALIVE && timingEnabled()) {
    packet.length=3; packet.body[0]='W'; packet.body[1]='T'; packet.body[2]=1;
    // V1 peers ignore a V2 offer. Alternate with V1 until a V2 peer confirms,
    // using the existing heartbeat ACK rather than extra negotiation packets.
    if (p.timing_version==2) packet.body[2]=2;
    else if (p.timing_version==1) {
      p.timing_probe_v2=!p.timing_probe_v2; packet.body[2]=p.timing_probe_v2 ? 1 : 2;
    } else p.timing_probe_v2=false;
    // An older peer disables timing on an unknown offer. Use ordinary DATA
    // until the next heartbeat confirms which format it actually accepted.
    if (packet.body[2]!=p.timing_version) p.timing_cap_generation=0;
  }
  // Only normal addressed readback is sampled. Broadcasts, pairing and OTA
  // retain their original wire format and transaction ownership.
  const bool timed=kind==DATA && frame && frame->dst==p.addr && timingEnabled() && p.timing_capable &&
    p.timing_cap_generation==timing_generation_.load() &&
    !firmware_addr_.load() && (frame->cmd==CMD_DISPLAY_STATUS || frame->cmd==CMD_GET_TELEMETRY ||
    frame->cmd==CMD_DISPLAY_ALARMS || frame->cmd==CMD_DISPLAY_MODULE_LIST ||
    frame->cmd==CMD_DISPLAY_MODULE_DETAIL || frame->cmd==CMD_DISPLAY_DETAIL_PAGE);
  if (timed) {
    if (!++timing_token_) ++timing_token_;
    setTimedFrame(packet,*frame,timing_token_,0,p.timing_version==2 ? 2 : 1);
    p.timing.begin(timing_token_,frame->seq,frame->cmd,micros(),timing_generation_.load());
  }
  uint8_t key[16];
  errno=0;
  const bool ok=derive(p.uid,key) && sendPacket(fd_,p.endpoint,packet,key);
  if (!ok && p.addr>=0x40 && p.addr<=0x4f) {
    const int error=errno;
    portENTER_CRITICAL(&timing_mux_);
    send_failures_[p.addr-0x40].note(millis(),error,kind,frame ? frame->cmd : 0,frame ? frame->seq : 0);
    portEXIT_CRITICAL(&timing_mux_);
  }
  if (timed) {
    if (!ok) p.timing.reset();
    else if (p.addr>=0x40 && p.addr<=0x4f) {
      portENTER_CRITICAL(&timing_mux_);
      auto& stats=timing_stats_[p.addr-0x40]; stats.supported=true; ++stats.sent;
      portEXIT_CRITICAL(&timing_mux_);
    }
  }
  return ok;
}
void MasterDisplayWifi::resetTiming() {
  portENTER_CRITICAL(&timing_mux_);
  timing_generation_.fetch_add(1);
  for (auto& stats:timing_stats_) stats={};
  portEXIT_CRITICAL(&timing_mux_);
}
void MasterDisplayWifi::setTimingEnabled(bool enabled) {
  const bool previous=timing_enabled_.exchange(enabled);
  if (enabled && !previous) resetTiming();
  else if (!enabled && previous) timing_generation_.fetch_add(1);
}
ofe_wifi_timing::Snapshot MasterDisplayWifi::timingSnapshot(uint8_t addr) {
  ofe_wifi_timing::Snapshot out;
  if (addr>=0x40 && addr<=0x4f) {
    portENTER_CRITICAL(&timing_mux_); out=timing_stats_[addr-0x40]; portEXIT_CRITICAL(&timing_mux_);
  }
  return out;
}
ofe_wifi::SendFailures MasterDisplayWifi::sendFailures(uint8_t addr) {
  ofe_wifi::SendFailures out;
  if (addr>=0x40 && addr<=0x4f) {
    portENTER_CRITICAL(&timing_mux_); out=send_failures_[addr-0x40]; portEXIT_CRITICAL(&timing_mux_);
  }
  return out;
}
void MasterDisplayWifi::resetPeerTiming(Peer& p) {
  p.rx_order.reset();
  p.timing_capable=false; p.timing.reset();
  p.timing_version=0; p.timing_probe_v2=false; p.timing_cap_generation=0;
  if (p.addr>=0x40 && p.addr<=0x4f) {
    portENTER_CRITICAL(&timing_mux_); timing_stats_[p.addr-0x40]={}; portEXIT_CRITICAL(&timing_mux_);
  }
}
void MasterDisplayWifi::responseProcessed(const Frame& frame) {
  if (!timingEnabled()) return;
  Peer* p=peer(frame.src);
  if (!p || p->addr<0x40 || p->addr>0x4f) return;
  portENTER_CRITICAL(&timing_mux_);
  p->timing.dispatched(frame.seq,frame.cmd,micros(),timing_generation_.load(),timing_stats_[p->addr-0x40]);
  portEXIT_CRITICAL(&timing_mux_);
}
bool MasterDisplayWifi::routeHook(void* self,const Frame& f) {
  return static_cast<MasterDisplayWifi*>(self)->route(f);
}
void MasterDisplayWifi::beginFirmware(uint8_t addr) {
  firmware_bulk_diagnostics_.reset();
  firmware_wifi_=active(addr);
  const Peer* p=peer(addr);
  firmware_uid_=p ? p->uid : 0;
  firmware_bulk_available_=firmware_wifi_ && p && p->connected;
  firmware_bulk_confirmed_=false;
  firmware_bulk_retry_pending_=false;
  firmware_bulk_retry_started_ms_=0;
  firmware_bulk_retry_delay_ms_=2000;
  firmware_bulk_request_=esp_random();
  if (!firmware_bulk_request_) firmware_bulk_request_=1;
  firmware_addr_.store(addr);
}
void MasterDisplayWifi::endFirmware() {
  firmware_addr_.store(0);
  firmware_uid_=0;
  firmware_wifi_=false;
  firmware_bulk_available_=false;
  firmware_bulk_confirmed_=false;
  firmware_bulk_retry_pending_=false;
  firmware_bulk_retry_started_ms_=0;
  firmware_bulk_retry_delay_ms_=2000;
}
bool MasterDisplayWifi::firmwareBulkChunk(uint8_t addr, uint32_t offset,
                                          const uint8_t* data, uint16_t len) {
  if (!firmwareBulkAvailable(addr) || !data || !len || len>BULK_DATA_MAX || fd_<0) return false;
  Peer* p=peer(addr);
  uint8_t key[16];
  if (!p || p->uid!=firmware_uid_ || !p->connected || !active(addr) || !derive(p->uid,key)) {
    firmware_bulk_available_=false;
    return false;
  }
  uint32_t request=++firmware_bulk_request_;
  if (!request) request=++firmware_bulk_request_;
  constexpr uint8_t attempts=3;
  constexpr uint32_t ack_timeout_ms=750;
  for (uint8_t attempt=0;attempt<attempts;++attempt) {
    firmware_bulk_diagnostics_.note(ofe_wifi_ota::Tx);
    if (!sendBulkPacket(fd_,p->endpoint,false,p->mode,STATUS_OK,p->uid,p->client,p->server,
                        request,offset,data,len,key)) {
      firmware_bulk_diagnostics_.note(ofe_wifi_ota::TxFail);
      continue;
    }
    const uint32_t started=millis();
    uint32_t last_poll_us=micros();
    bool replied=false;
    while ((uint32_t)(millis()-started)<ack_timeout_ms) {
      const uint32_t poll_us=micros();
      firmware_bulk_diagnostics_.pollGap(uint32_t(poll_us-last_poll_us));
      last_poll_us=poll_us;
      uint8_t magic[4]; sockaddr_in peek_from={}; socklen_t peek_len=sizeof(peek_from);
      const int peeked=recvfrom(fd_,magic,sizeof(magic),MSG_PEEK|MSG_DONTWAIT,
                                reinterpret_cast<sockaddr*>(&peek_from),&peek_len);
      if (peeked<=0) { delay(1); continue; }
      if (peeked==4 && (!memcmp(magic,"OFA1",4) || !memcmp(magic,"OFB1",4))) {
        uint8_t raw[BULK_PACKET_MAX]; sockaddr_in from={}; socklen_t from_len=sizeof(from);
        const int n=recvfrom(fd_,raw,sizeof(raw),MSG_DONTWAIT,reinterpret_cast<sockaddr*>(&from),&from_len);
        if (n<=0) { firmware_bulk_diagnostics_.note(ofe_wifi_ota::ReadFail); continue; }
        firmware_bulk_diagnostics_.note(ofe_wifi_ota::Rx);
        BulkPacketView ack;
        if (!samePeer(from,p->endpoint)) { firmware_bulk_diagnostics_.note(ofe_wifi_ota::Endpoint); continue; }
        if (!decodeBulk(raw,n,key,ack) || !ack.ack) { firmware_bulk_diagnostics_.note(ofe_wifi_ota::Invalid); continue; }
        if (ack.uid!=p->uid || ack.client!=p->client || ack.server!=p->server || ack.mode!=p->mode) {
          firmware_bulk_diagnostics_.note(ofe_wifi_ota::Session); continue;
        }
        if (ack.request!=request) { firmware_bulk_diagnostics_.note(ofe_wifi_ota::Request); continue; }
        p->seen=millis(); publish(*p);
        firmware_bulk_diagnostics_.pollGap(uint32_t(micros()-last_poll_us));
        replied=true;
        if (ack.status==STATUS_OK && ack.offset==offset+len) {
          firmwareBulkSucceeded();
          return true;
        }
        firmware_bulk_diagnostics_.note(ack.status!=STATUS_OK ? ofe_wifi_ota::Status : ofe_wifi_ota::Offset);
        break;
      } else {
        // Keep control/keepalive traffic moving while awaiting the bulk ACK.
        Frame ignored;
        receive(ignored);
      }
    }
    firmware_bulk_diagnostics_.pollGap(uint32_t(micros()-last_poll_us));
    if (!replied) firmware_bulk_diagnostics_.note(ofe_wifi_ota::Timeout);
  }
  // Fall back for this block without permanently slowing an already proven
  // bulk-capable display after a transient flash-write or radio stall.
  firmwareBulkFailed();
  return false;
}
bool MasterDisplayWifi::rebindAddress(uint64_t uid, uint8_t new_addr) {
  if (!uid || new_addr<0x40 || new_addr>0x4f) return false;
  for (auto& p:peers_) {
    if (p.uid!=uid) continue;
    if (p.addr>=0x40 && p.addr<=0x4f)
      published_seen_[p.addr-0x40].store(0,std::memory_order_relaxed);
    p.addr=new_addr;
    resetPeerTiming(p);
    publish(p);
    return true;
  }
  return false;
}
bool MasterDisplayWifi::pollHook(void* self,Frame& f) {
  auto* wifi=static_cast<MasterDisplayWifi*>(self);
  // Keepalive/handshake packets are consumed without producing an OFE frame.
  // Look behind them before the scheduler expires an already queued response.
  for (uint8_t i=0;i<4;++i) {
    if (wifi->receive(f)) return true;
    if (!wifi->received_packet_) break;
  }
  return false;
}
bool MasterDisplayWifi::route(const Frame& frame) {
  if (firmware_addr_ && frame.dst==firmware_addr_) {
    if (!firmware_wifi_) return false;
    Peer* p=peer(frame.dst);
    if (!p || p->uid!=firmware_uid_ || !p->connected || !active(frame.dst)) {
      // The WiFi peer may disappear after FW_BEGIN. Returning "handled" here
      // used to swallow every retry, including FW_ABORT, so the master could
      // remain in an update session until the HTTP request timed out. Let the
      // normal transport try the physical bus as a bounded fallback instead.
      return false;
    }
    // Only suppress the physical bus after the UDP datagram was actually
    // accepted by the socket layer. A failed send must remain retryable.
    return send(*p,DATA,&frame);
  }
  if (physical_) return false;
  if (frame.dst==ADDR_BROADCAST) {
    if (frame.cmd==CMD_LED_SYNC || frame.cmd==CMD_LOCATE_SYNC || frame.cmd==CMD_DISPLAY_UPDATE)
      for (auto& p:peers_) if (active(p.addr) && p.connected) send(p,DATA,&frame);
    return false;
  }
  Peer* p=peer(frame.dst);
  if (!p || !active(frame.dst)) return false;
  // Suppress the serial path only after the complete command was accepted by
  // the UDP socket. This keeps every display command retryable when WiFi has a
  // transient send failure instead of silently losing an option/detail frame.
  return send(*p,DATA,&frame);
}
bool MasterDisplayWifi::receive(Frame& frame) {
  received_packet_=false;
  const uint32_t expiry_now=millis();
  for (auto& peer:peers_) {
    if (peer.connected && (uint32_t)(expiry_now-peer.seen)>=5000UL) {
      peer.connected=false;
      publish(peer);
    }
  }
  if (!ready_ || !master_network_ready()) return false;
  if (fd_<0) {
    if (socket_retry_ms_ && (uint32_t)(millis()-socket_retry_ms_)<3000) return false;
    socket_retry_ms_=millis(); fd_=socketOpen(PORT);
    if (fd_<0) return false;
  }
  // One datagram per poll bounds authentication work under unsolicited traffic.
  uint8_t raw[PACKET_MAX+1]; sockaddr_in from={}; socklen_t from_len=sizeof(from);
  int n=recvfrom(fd_,raw,sizeof(raw),MSG_DONTWAIT,reinterpret_cast<sockaddr*>(&from),&from_len);
  const uint32_t received_us=micros();
  if (timingEnabled()) for (auto& peer:peers_) peer.timing.polled(received_us);
  received_packet_=n>=0;
  if (n>=int(BULK_HEADER+TAG) && !memcmp(raw,"OFA1",4) && firmware_addr_.load()) {
    // A shaped ACK consumed outside a bulk wait; not authenticated here. It
    // may be late, unrelated or malformed, so this is diagnostic evidence only.
    firmware_bulk_diagnostics_.note(ofe_wifi_ota::Unclaimed);
    return false;
  }
  if (n<(int)(HEADER+TAG) || n>(int)PACKET_MAX) return false;
  uint64_t uid=get_u64_le(raw+6); uint8_t key[16]; Packet msg;
  if (!derive(uid,key) || !decode(raw,n,key,msg)) return false;
  Peer* p=nullptr;
  for (auto& candidate:peers_) if (candidate.uid==uid) { p=&candidate; break; }
  if (!p) for (auto& candidate:peers_) if (!candidate.uid) { p=&candidate; p->uid=uid; break; }
  if (!p) return false;
  const uint32_t now=millis();
  if (msg.kind==HELLO && msg.client && !msg.server && !msg.counter && msg.length==0 && msg.mode!=WIRED) {
    if (p->connected && (uint32_t)(now-p->seen)<3000) return false;
    if (p->pending_client!=msg.client || !samePeer(p->pending_endpoint,from) || (uint32_t)(now-p->pending_ms)>5000) {
      p->pending_client=msg.client; p->pending_server=nonce(); p->pending_endpoint=from; p->pending_ms=now;
    }
    Packet challenge; challenge.kind=CHALLENGE; challenge.uid=uid; challenge.mode=msg.mode;
    challenge.client=msg.client; challenge.server=p->pending_server;
    sendPacket(fd_,from,challenge,key); return false;
  }
  if (msg.kind==PROOF && msg.length==0 && msg.counter==0 && msg.client==p->pending_client &&
      msg.server==p->pending_server && msg.server && samePeer(from,p->pending_endpoint) && (uint32_t)(now-p->pending_ms)<=5000) {
    uint8_t addr=0;
    for (uint8_t i=0;i<registry_->count();++i) {
      const auto& rec=registry_->at(i);
      if (rec.uid==uid) { if (rec.type!=MODULE_DISPLAY) return false; addr=rec.addr; break; }
    }
    if (!addr) for (uint8_t a=0x40;a<=0x4f;++a) if (!registry_->find(a)) { addr=a; break; }
    if (addr<0x40 || addr>0x4f) return false;
    ModuleRecord* rec=registry_->bindUidToAddress(uid,addr); if (!rec) return false;
    rec->type=MODULE_DISPLAY;
    // Retain identity/alias; INFO and CAPS are refreshed through normal discovery.
    if (!rec->caps) rec->caps=CAP_DISPLAY | CAP_DISPLAY_HYBRID;
    // Keep availability through a cable/WiFi handover. Normal discovery refreshes
    // identity, and only failed requests may turn an online module offline.
    rec->consecutive_timeouts=0;
    rec->last_seen_ms=now;
    rec->display_async_pending=false;
    rec->display_async_seq=0xFF;
    rec->display_async_cmd=0;
    rec->display_async_started_ms=0;
    rec->display_async_timeout_ms=0;
    p->connected=false; publish(*p);
    p->addr=addr; p->client=msg.client; p->server=msg.server; p->endpoint=from;
    p->mode=msg.mode; p->rx=0; p->tx=0; p->seen=now; p->connected=true; p->wired_probes=0;
    resetPeerTiming(*p);
    publish(*p);
    p->pending_client=0; p->pending_server=0;
    Packet ready; ready.kind=READY; ready.uid=uid; ready.mode=p->mode; ready.client=p->client; ready.server=p->server;
    ready.length=1; ready.body[0]=addr; sendPacket(fd_,from,ready,key);
    frame=Frame(); frame.dst=ADDR_MASTER; frame.src=addr; frame.cmd=CMD_DISCOVER_MODULES|0x80; frame.len=15;
    memset(frame.payload,0,15); frame.payload[0]=STATUS_OK; frame.payload[1]=MODULE_DISPLAY;
    put_u64_le(frame.payload+2,uid); frame.payload[10]=addr;
    return true;
  }
  // A lost READY may cause repeated PROOF; acknowledge without resetting counters.
  if (msg.kind==PROOF && p->connected && msg.client==p->client && msg.server==p->server &&
      samePeer(from,p->endpoint) && !msg.counter && !msg.length) {
    Packet ready; ready.kind=READY; ready.uid=uid; ready.mode=p->mode; ready.client=p->client; ready.server=p->server;
    ready.length=1; ready.body[0]=p->addr; sendPacket(fd_,from,ready,key); return false;
  }
  if (!p->connected || !samePeer(from,p->endpoint) ||
      !inSession(msg,p->uid,p->client,p->server,p->mode,
        (msg.kind==DATA || msg.kind==TIMED_DATA) ? 0 : p->rx)) return false;
  if (msg.kind==LEAVE) { p->rx=msg.counter; p->connected=false; publish(*p); return false; }
  if (msg.kind==KEEPALIVE && (!msg.length || timingOffer(msg.body,msg.length))) {
    p->timing_capable=timingOffer(msg.body,msg.length);
    p->timing_version=p->timing_capable ? msg.body[2] : 0;
    p->timing_cap_generation=p->timing_capable ? timing_generation_.load() : 0;
    if (p->addr>=0x40 && p->addr<=0x4f) {
      portENTER_CRITICAL(&timing_mux_);
      timing_stats_[p->addr-0x40].supported=p->timing_capable;
      timing_stats_[p->addr-0x40].version=p->timing_version;
      portEXIT_CRITICAL(&timing_mux_);
    }
    p->rx_order.heartbeat(msg.counter,now);
    p->rx=msg.counter; p->seen=now; publish(*p); send(*p,KEEPALIVE); return false;
  }
  uint32_t token=0,display_us=0,display_poll_us=UINT32_MAX;
  const bool timed=msg.kind==TIMED_DATA;
  if (!(timed ? getTimedFrame(msg,frame,token,display_us,&display_poll_us) : (msg.kind==DATA && getFrame(msg,frame))) ||
      frame.src!=p->addr || frame.dst!=ADDR_MASTER || !(frame.cmd&0x80)) return false;
  if (!p->rx_order.accepts(msg.counter,p->rx,now,frame.cmd)) return false;
  p->rx_order.received(msg.counter);
  if (timed && timingEnabled() && p->addr>=0x40 && p->addr<=0x4f) {
    portENTER_CRITICAL(&timing_mux_);
    p->timing.finish(token,frame.seq,frame.cmd,display_us,received_us,now,timing_generation_.load(),timing_stats_[p->addr-0x40],display_poll_us);
    portEXIT_CRITICAL(&timing_mux_);
  }
  if (msg.counter>p->rx) p->rx=msg.counter;
  p->seen=now;
  publish(*p);
  return true;
}
