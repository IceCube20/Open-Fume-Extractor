#pragma once

bool ttlReferenceValidLocked();

struct Config { uint32_t first,last,step,count,size,gap; String mode; int pattern; bool raw=false; uint32_t byteGap=0; int clock=0; int32_t offset=0; bool native=true; uint32_t fifo=32, buffer=8192, timeout=20; uint32_t accuracy=100, confirm=1000; } cfg;
QueueHandle_t uartEvents[2]={nullptr,nullptr};
uint32_t uartFaults[2][4]={};
uint32_t uartQueueFull[2]={};
constexpr unsigned UART_EVENT_QUEUE_LENGTH=384;
bool uartOwned[2]={},uartRxActive[2]={};
char uartInitError[320]={};
constexpr uint32_t UART_RX_MASK=UART_INTR_RXFIFO_FULL|UART_INTR_RXFIFO_TOUT|UART_INTR_RXFIFO_OVF|
  UART_INTR_PARITY_ERR|UART_INTR_FRAM_ERR|UART_INTR_BRK_DET;
struct UartFaultDelta { uint64_t uart=0, queue=0; };
String uartInfo;
const uint32_t rates[]={9600,19200,38400,57600,115200,230400,250000,460800,500000,921600,1000000,1500000,2000000,2500000,3000000,4000000};
double pairEstimate(uint32_t baud){return 2.0*(10000000.0*cfg.size/baud + (double)cfg.size*cfg.byteGap + cfg.gap + cfg.timeout*1000.0 + 12000000.0/baud)+1000.0;}
const char* names[]={"00","FF","55","AA","01","80","7F","FE","PRBS7","PRBS15"};
uint8_t tx[4096],rx[4096];
uint32_t dropped=0; uint64_t bitHist[8]={}, posHist[8]={};
struct Stats { uint64_t ok=0,bad=0,missing=0,extra=0,bits=0,compared=0,bytes=0,crc=0,us=0; bool uart=false,txErrors=false,queue=false,invalid=false,monitored=false; };
uint16_t crc16(const uint8_t* p,size_t n){uint16_t c=0xffff;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^((c&1)?0xa001:0);}return c;}
void pattern(int k,uint32_t seq,size_t n){const uint8_t fixed[]={0,255,85,170,1,128,127,254}; uint16_t s=(seq%127)+1;if(k==9)s=(seq%32767)+1;for(size_t i=0;i<n;i++){if(k<8)tx[i]=fixed[k];else{uint8_t b=0;for(int j=0;j<8;j++){b=(b<<1)|(s&1);uint16_t f=(s^(s>>1))&1;s=(s>>1)|(f<<(k==8?6:14));}tx[i]=b;}}if(!cfg.raw&&n>=3){uint16_t c=crc16(tx,n-2);tx[n-2]=c;tx[n-1]=c>>8;}}
uart_port_t portOf(HardwareSerial &u){return &u==&U1?UART_NUM_1:UART_NUM_2;}
bool drain(HardwareSerial &u){
  if(cfg.native)return uart_flush_input(portOf(u))==ESP_OK;
  while(u.available())u.read();
  return true;
}
bool sendData(HardwareSerial &u,const uint8_t* data,size_t n){
  if(cfg.native){
    const int written=uart_write_bytes(portOf(u),(const char*)data,n);
    const esp_err_t done=uart_wait_tx_done(portOf(u),pdMS_TO_TICKS(1000));
    return written>=0&&(size_t)written==n&&done==ESP_OK;
  }
  const size_t written=u.write(data,n);u.flush();return written==n;
}
int readByte(HardwareSerial &u){if(!cfg.native)return u.available()?u.read():-1;uint8_t b;return uart_read_bytes(portOf(u),&b,1,0)==1?b:-1;}
UartFaultDelta collectEvents(){
  UartFaultDelta faults;
  if(!cfg.native)return faults;
  for(unsigned i=0;i<2;i++){
    QueueHandle_t queue=uartEvents[i];
    if(!queue)continue;
    const bool full=uxQueueSpacesAvailable(queue)==0;
    uint32_t counts[4]={};uart_event_t event;
    while(xQueueReceive(queue,&event,0)==pdTRUE){
      const int k=event.type==UART_FIFO_OVF?0:event.type==UART_BUFFER_FULL?1:
        (event.type==UART_FRAME_ERR||event.type==UART_BREAK)?2:event.type==UART_PARITY_ERR?3:-1;
      if(k>=0){counts[k]++;faults.uart++;}
    }
    // A full queue may have dropped error events: never certify this sample.
    if(full)faults.queue++;
    xSemaphoreTake(lock,portMAX_DELAY);
    for(unsigned k=0;k<4;k++)uartFaults[i][k]+=counts[k];
    if(full)uartQueueFull[i]++;
    xSemaphoreGive(lock);
  }
  return faults;
}
bool statsFailed(const Stats& s){
  return s.bad||s.missing||s.extra||s.bits||s.crc||s.uart||s.txErrors||s.queue||s.invalid;
}
bool statsPassed(const Stats& s){return s.ok&&s.monitored&&!statsFailed(s);}
bool nativeInitCheck(esp_err_t code,uart_port_t port,const char* step,uint32_t baud){
  if(code==ESP_OK)return true;
  snprintf(uartInitError,sizeof(uartInitError),
    "UART%d Initialisierung fehlgeschlagen: %s %s (0x%lX), %lu Bd, Heap=%lu, Block=%lu, RX=%lu",
    (int)port,step,esp_err_to_name(code),(unsigned long)code,(unsigned long)baud,
    (unsigned long)ESP.getFreeHeap(),(unsigned long)ESP.getMaxAllocHeap(),(unsigned long)cfg.buffer);
  xSemaphoreTake(lock,portMAX_DELAY);uartInfo=uartInitError;
  if(errors.length()<12000){errors+=uartInitError;errors+='\n';}
  xSemaphoreGive(lock);Serial.printf("[UART] %s\n",uartInitError);
  return false;
}
unsigned nativeQueueLength(){
  const unsigned events=(cfg.size+cfg.fifo-1)/cfg.fifo+64;
  return events<128?128:events>UART_EVENT_QUEUE_LENGTH?UART_EVENT_QUEUE_LENGTH:events;
}
bool initNative(uart_port_t p,int txPin,int rxPin,uint32_t baud){
  const unsigned index=(unsigned)p-1;
  if(uart_is_driver_installed(p)&&!uartOwned[index])
    return nativeInitCheck(ESP_ERR_INVALID_STATE,p,"driver already in use",baud);
  uart_config_t config={};config.baud_rate=baud;config.data_bits=UART_DATA_8_BITS;
  config.parity=UART_PARITY_DISABLE;config.stop_bits=UART_STOP_BITS_1;
  config.flow_ctrl=UART_HW_FLOWCTRL_DISABLE;
  config.source_clk=cfg.clock==2?UART_SCLK_REF_TICK:UART_SCLK_APB;
  if(!nativeInitCheck(uart_param_config(p,&config),p,"uart_param_config",baud)||
     !nativeInitCheck(uart_set_pin(p,txPin,rxPin,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE),p,"uart_set_pin",baud))return false;
  if(!uartOwned[index]){
    const esp_err_t code=uart_driver_install(p,cfg.buffer,0,nativeQueueLength(),&uartEvents[index],0);
    if(code!=ESP_OK){uartEvents[index]=nullptr;return nativeInitCheck(code,p,"uart_driver_install",baud);}
    uartOwned[index]=true;uartRxActive[index]=true;
  }
  if(!nativeInitCheck(uart_set_rx_full_threshold(p,cfg.fifo),p,"uart_set_rx_full_threshold",baud))return false;
  if(!nativeInitCheck(uart_disable_intr_mask(p,UART_RX_MASK),p,"uart_disable_intr_mask",baud))return false;
  uartRxActive[index]=false;
  return true;
}
bool armReceive(uint32_t baud){
  // Both TX pins and clocks must be stable before judging UART errors.
  for(unsigned i=0;i<2;i++){
    const uart_port_t port=(uart_port_t)(i+1);
    if(!nativeInitCheck(uart_flush_input(port),port,"uart_flush_input",baud)||
       !nativeInitCheck(uart_clear_intr_status(port,UART_RX_MASK),port,"uart_clear_intr_status",baud))return false;
    xQueueReset(uartEvents[i]);
  }
  for(unsigned i=0;i<2;i++){
    const uart_port_t port=(uart_port_t)(i+1);
    uartRxActive[i]=true;
    if(!nativeInitCheck(uart_enable_rx_intr(port),port,"uart_enable_rx_intr",baud)||
       !nativeInitCheck(uart_enable_intr_mask(port,UART_INTR_PARITY_ERR|UART_INTR_FRAM_ERR|UART_INTR_BRK_DET),
         port,"uart_enable_intr_mask",baud))return false;
  }
  return true;
}
UartFaultDelta pauseReceive(){
  UartFaultDelta faults;
  if(cfg.native){
    for(unsigned i=0;i<2;i++)if(uartOwned[i]&&uartRxActive[i]){
      if(uart_disable_intr_mask((uart_port_t)(i+1),UART_RX_MASK)!=ESP_OK)faults.uart++;
      else uartRxActive[i]=false;
    }
    const UartFaultDelta pending=collectEvents();
    faults.uart+=pending.uart;faults.queue+=pending.queue;
  }
  return faults;
}
UartFaultDelta closePorts(){
  const UartFaultDelta faults=pauseReceive();
  if(cfg.native){
    for(unsigned i=0;i<2;i++){
      if(uartOwned[i]&&uart_is_driver_installed((uart_port_t)(i+1)))uart_driver_delete((uart_port_t)(i+1));
      uartOwned[i]=uartRxActive[i]=false;uartEvents[i]=nullptr;
    }
  }else{U1.end();U2.end();}
  return faults;
}
void setStatus(String s){xSemaphoreTake(lock,portMAX_DELAY);statusText=s;xSemaphoreGive(lock);}
void packet(HardwareSerial &a,HardwareSerial &b,uint32_t baud,int k,uint32_t seq,Stats &s){
  const size_t n=cfg.size;s.monitored=cfg.native;
  UartFaultDelta faults=collectEvents();
  pattern(k,seq,n);
  bool sent=drain(b);sent=drain(a)&&sent;
  const uint32_t started=micros();
  if(cfg.byteGap){
    for(size_t i=0;i<n;i++){sent=sendData(a,tx+i,1)&&sent;delayMicroseconds(cfg.byteGap);}
  }else sent=sendData(a,tx,n)&&sent;
  size_t got=0,extra=0;
  const uint32_t wait=cfg.timeout*1000UL+12000000ULL/baud,ended=micros();
  while((uint32_t)(micros()-ended)<wait){
    while(true){const int value=readByte(b);if(value<0)break;if(got<n)rx[got++]=value;else extra++;}
    if(got==n&&(uint32_t)(micros()-ended)>max(200UL,(unsigned long)(20000000UL/baud)))break;
    delayMicroseconds(20);
  }
  if(cfg.gap)delayMicroseconds(cfg.gap);
  const UartFaultDelta after=collectEvents();
  faults.uart+=after.uart;faults.queue+=after.queue;
  s.uart=s.uart||faults.uart;s.queue=s.queue||faults.queue;s.txErrors=s.txErrors||!sent;
  bool good=sent&&got==n&&!extra&&!faults.uart&&!faults.queue;
  size_t first=n;
  if(got==n&&!extra){
    s.compared+=n;
    for(size_t i=0;i<n;i++)if(tx[i]!=rx[i]){
      good=false;if(first==n)first=i;
      const unsigned diff=tx[i]^rx[i];s.bits+=__builtin_popcount(diff);
      xSemaphoreTake(lock,portMAX_DELAY);posHist[i%8]++;
      for(unsigned j=0;j<8;j++)if(diff&(1<<j))bitHist[j]++;
      xSemaphoreGive(lock);
    }
    if(!cfg.raw&&n>=3&&crc16(rx,n-2)!=(uint16_t)(rx[n-2]|(rx[n-1]<<8))){s.crc++;good=false;}
  }
  s.missing+=n-got;s.extra+=extra;
  if(good){s.ok++;s.bytes+=!cfg.raw&&n>=3?n-2:n;}
  else{
    s.bad++;xSemaphoreTake(lock,portMAX_DELAY);
    if(errors.length()<12000){
      char line[240];
      snprintf(line,sizeof(line),"%lu Baud %s Paket %lu: RX=%u/%u extra=%u erste Abweichung=%d UART=%llu Queue=%llu TX=%s\n",
        (unsigned long)baud,names[k],(unsigned long)seq,(unsigned)got,(unsigned)n,(unsigned)extra,first==n?-1:(int)first,
        (unsigned long long)faults.uart,(unsigned long long)faults.queue,sent?"OK":"FAIL");
      errors+=line;const size_t start=first<n&&first>8?first-8:0;
      errors+="TX: ";for(size_t i=start;i<n&&i<start+24;i++){char h[4];snprintf(h,4,"%02X ",tx[i]);errors+=h;}
      errors+="\nRX: ";for(size_t i=start;i<got&&i<start+24;i++){char h[4];snprintf(h,4,"%02X ",rx[i]);errors+=h;}
      errors+='\n';
    }else dropped++;
    xSemaphoreGive(lock);
  }
  s.us+=(uint32_t)(micros()-started);
}
void invalidateStage(Stats (&st)[2][10],const UartFaultDelta& faults,uint32_t baud){
  if(!faults.uart&&!faults.queue)return;
  // Late errors cannot be assigned to a packet; invalidate the whole stage.
  for(auto& direction:st)for(auto& sample:direction)if(sample.ok+sample.bad)sample.invalid=true;
  xSemaphoreTake(lock,portMAX_DELAY);
  if(errors.length()<12000){
    char line[180];snprintf(line,sizeof(line),"%lu Baud: stage invalid, late UART=%llu Queue=%llu\n",
      (unsigned long)baud,(unsigned long long)faults.uart,(unsigned long long)faults.queue);errors+=line;
  }else dropped++;
  xSemaphoreGive(lock);
}
struct Result { uint32_t baud; uint8_t d,k; Stats st; }; 
static_assert(sizeof(Result)<=96,"Keep result flags compact for ESP32 heap headroom");
Result *results=nullptr; size_t used=0, capacity=0;
void formatRow(char *line,size_t len,const Result &r){const Stats &s=r.st;char ber[32];if(s.compared&&!s.missing&&!s.extra&&!s.uart&&!s.txErrors&&!s.queue&&!s.invalid)snprintf(ber,sizeof(ber),"%.3e",(double)s.bits/(8.0*s.compared));else strcpy(ber,"N/A");snprintf(line,len,"%lu,%s,%s,%llu,%llu,%llu,%llu,%llu,%llu,%s,%.0f,%s\n",(unsigned long)r.baud,r.d?"2>1":"1>2",names[r.k],(unsigned long long)s.ok,(unsigned long long)s.bad,(unsigned long long)s.missing,(unsigned long long)s.extra,(unsigned long long)s.crc,(unsigned long long)s.bits,ber,s.us?1e6*s.bytes/s.us:0.0,statsFailed(s)||!s.ok?"FAIL":s.monitored?"PASS":"UNVERIFIED");}
void publish(uint32_t baud,int d,int k,const Stats &s){Result r{baud,(uint8_t)d,(uint8_t)k,s};xSemaphoreTake(lock,portMAX_DELAY);if(used<capacity)results[used++]=r;xSemaphoreGive(lock);char line[300];formatRow(line,sizeof(line),r);Serial.print(line);}
bool ttlReferenceValidLocked(){bool valid=statusText.startsWith("Fertig.")&&cfg.mode=="auto"&&cfg.native&&cfg.clock==1&&cfg.fifo==32&&cfg.buffer==8192&&cfg.timeout==20&&cfg.size==256&&cfg.count==100&&cfg.gap==500&&cfg.byteGap==0&&cfg.offset==0&&!cfg.raw&&cfg.pattern==-1&&progressDone.load()==progressTotal.load()&&progressDone.load()>=3200;uint64_t total=0;for(size_t i=0;i<used;i++){auto &r=results[i];total+=r.st.ok;if(!statsPassed(r.st))valid=false;}for(uint32_t b:rates){unsigned n=0;for(size_t i=0;i<used;i++)if(results[i].baud==b&&results[i].st.ok)n++;if(n<20)valid=false;}valid=valid&&total==progressDone.load();for(unsigned p=0;p<2;p++){if(uartQueueFull[p])valid=false;for(unsigned k=0;k<4;k++)if(uartFaults[p][k])valid=false;}return valid;}
void worker(void*){uint32_t index=0,baud=cfg.first,best=0,lo[2]={},hi[2]={},tested[64]={}; unsigned nt=0,phase=0; uint32_t stageCount=cfg.count; bool autoFine=false; do{if(cfg.mode=="auto"&&!autoFine)baud=rates[index];progressBaud=baud;if(cfg.native){if(!initNative(UART_NUM_1,UART1_TX,UART1_RX,baud)||!initNative(UART_NUM_2,UART2_TX,UART2_RX,(uint32_t)((int64_t)baud+cfg.offset))){closePorts();setStatus(uartInitError[0]?uartInitError:"UART Initialisierung fehlgeschlagen");progressElapsed=millis()-progressStart.load();running=false;vTaskDelete(nullptr);return;}}else{U1.setRxBufferSize(cfg.buffer);U2.setRxBufferSize(cfg.buffer);U1.setClockSource(cfg.clock==2?UART_CLK_SRC_REF_TICK:UART_CLK_SRC_APB);U2.setClockSource(cfg.clock==2?UART_CLK_SRC_REF_TICK:UART_CLK_SRC_APB);U1.begin(baud,SERIAL_8N1,UART1_RX,UART1_TX);U2.begin((uint32_t)((int64_t)baud+cfg.offset),SERIAL_8N1,UART2_RX,UART2_TX);U1.setRxFIFOFull(cfg.fifo);U2.setRxFIFOFull(cfg.fifo);}delay(30);if(cfg.native&&!armReceive(baud)){closePorts();setStatus(uartInitError);progressElapsed=millis()-progressStart.load();running=false;vTaskDelete(nullptr);return;}Serial.printf("UART registers: CLKDIV1=%08lx CLKDIV2=%08lx CONF0_1=%08lx CONF0_2=%08lx\n",(unsigned long)REG_READ(UART_CLKDIV_REG(1)),(unsigned long)REG_READ(UART_CLKDIV_REG(2)),(unsigned long)REG_READ(UART_CONF0_REG(1)),(unsigned long)REG_READ(UART_CONF0_REG(2)));uint32_t actual1=0,actual2=0;uart_get_baudrate(UART_NUM_1,&actual1);uart_get_baudrate(UART_NUM_2,&actual2);char info[220];snprintf(info,sizeof(info),"%s | Soll %lu | Ist %lu/%lu | CONF0 %08lx/%08lx | CLKDIV %08lx/%08lx",cfg.native?"ESP-IDF":"HardwareSerial",(unsigned long)baud,(unsigned long)actual1,(unsigned long)actual2,(unsigned long)REG_READ(UART_CONF0_REG(1)),(unsigned long)REG_READ(UART_CONF0_REG(2)),(unsigned long)REG_READ(UART_CLKDIV_REG(1)),(unsigned long)REG_READ(UART_CLKDIV_REG(2)));xSemaphoreTake(lock,portMAX_DELAY);uartInfo=info;xSemaphoreGive(lock);setStatus(String(phase==2?"Bestätigungstest: ":autoFine?"Adaptiver Feintest: ":"Test: ")+info);progressBaud=baud; progressPhase=phase==2?3:autoFine?2:cfg.mode=="auto"?1:cfg.mode=="stress"?5:cfg.mode=="fine"?4:6; uint32_t stageStart=millis(); uint32_t stagePairs=0; double futureUs=0;
if(!autoFine&&cfg.mode=="auto"){for(size_t j=index+1;j<sizeof(rates)/sizeof(rates[0]);j++)futureUs+=pairEstimate(rates[j])*cfg.count+30000.0;}
else if(cfg.mode=="fine"){for(uint32_t b=baud;cfg.last-b>=cfg.step;){b+=cfg.step;futureUs+=pairEstimate(b)*cfg.count+30000.0;}}
Stats st[2][10];bool pass=true;uint32_t seq=0;do{for(uint32_t p=0;p<stageCount&&!stopFlag;p++){int k=cfg.pattern<0?p%10:cfg.pattern;for(int d=0;d<2&&!stopFlag;d++){packet(d?U2:U1,d?U1:U2,baud,k,seq,st[d][k]);progressDone++;}seq++;vTaskDelay(1);stagePairs++;
if(cfg.mode!="stress"){double measured=1000.0*(uint32_t)(millis()-stageStart)/stagePairs; double perPair=stagePairs<3?pairEstimate(baud):measured; progressEta=(uint32_t)ceil((perPair*(stageCount-stagePairs)+futureUs)/1000000.0);}
}const UartFaultDelta tail=cfg.mode=="stress"&&!stopFlag?collectEvents():cfg.native?pauseReceive():closePorts();invalidateStage(st,tail,baud);if(cfg.mode=="stress"){xSemaphoreTake(lock,portMAX_DELAY);used=0;xSemaphoreGive(lock);}for(int d=0;d<2;d++)for(int k=0;k<10;k++)if(st[d][k].ok+st[d][k].bad){publish(baud,d,k,st[d][k]);if(!statsPassed(st[d][k]))pass=false;}}while(cfg.mode=="stress"&&!stopFlag);if(stopFlag)break;
if(cfg.mode=="auto"){
 bool dp[2]={true,true};for(int d=0;d<2;d++)for(int k=0;k<10;k++)if(st[d][k].ok+st[d][k].bad&&!statsPassed(st[d][k]))dp[d]=false;
 if(phase==2){if(!pass)best=0;break;}
 if(nt<64)tested[nt++]=baud;
 for(int d=0;d<2;d++){if(dp[d]&&baud>lo[d]){lo[d]=baud;if(hi[d]<=lo[d])hi[d]=0;}else if(!dp[d]&&baud>lo[d]&&(!hi[d]||baud<hi[d]))hi[d]=baud;}
 if(pass&&baud>best)best=baud;
 if(!autoFine&&++index<16)continue;
 // Search each directional boundary independently; bounded to 32 additional stages.
 autoFine=true;phase=1;uint32_t next=0;
 if(nt<48)for(int d=0;d<2&&!next;d++){if(lo[d]&&hi[d]>lo[d]&&hi[d]-lo[d]>cfg.accuracy){uint32_t mid=lo[d]+(hi[d]-lo[d])/2;bool seen=false;for(unsigned j=0;j<nt;j++)if(tested[j]==mid)seen=true;if(!seen)next=mid;}}
 if(next){baud=next;progressTotal=progressTotal.load()+2*cfg.count;progressEta=(uint32_t)ceil(pairEstimate(baud)*cfg.count/1000000.0);continue;}
 if(best&&cfg.confirm){phase=2;baud=best;stageCount=cfg.confirm;progressTotal=progressTotal.load()+2*stageCount;progressEta=(uint32_t)ceil(pairEstimate(baud)*stageCount/1000000.0);continue;}break;
}else if(pass)best=baud;
if(cfg.mode=="auto")break;else if(cfg.mode=="fine"&&cfg.last-baud>=cfg.step)baud+=cfg.step;else break;}while(!stopFlag);const UartFaultDelta finalFaults=closePorts();if(finalFaults.uart||finalFaults.queue){best=0;xSemaphoreTake(lock,portMAX_DELAY);for(size_t i=0;i<used;i++)results[i].st.invalid=true;xSemaphoreGive(lock);}setStatus(stopFlag?"Gestoppt":!cfg.native?"Fertig. UART-Hardware nicht überwacht; keine PASS-Freigabe.":String("Fertig. Höchste fehlerfreie Testrate: ")+best);progressElapsed=millis()-progressStart.load();progressEta=0;running=false;vTaskDelete(nullptr);}
