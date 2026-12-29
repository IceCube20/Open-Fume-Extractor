#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>
#include <cmath>
using std::max;
struct String:std::string {
  using std::string::string;
  String()=default;String(const std::string& s):std::string(s){}
  String(unsigned n):std::string(std::to_string(n)){}
  bool startsWith(const char* prefix)const{return rfind(prefix,0)==0;}
};
static String operator+(const String& s,unsigned n){return String(std::string(s)+std::to_string(n));}
using uart_port_t=int;using QueueHandle_t=void*;using esp_err_t=int;
constexpr int UART_NUM_1=1,UART_NUM_2=2,ESP_OK=0,ESP_ERR_INVALID_STATE=0x103,UART_CLK_SRC_REF_TICK=1,UART_CLK_SRC_APB=2,SERIAL_8N1=0,pdTRUE=1,portMAX_DELAY=0;
constexpr uint32_t UART_INTR_RXFIFO_FULL=1,UART_INTR_RXFIFO_TOUT=2,UART_INTR_RXFIFO_OVF=4,UART_INTR_PARITY_ERR=8,UART_INTR_FRAM_ERR=16,UART_INTR_BRK_DET=32;
constexpr int UART_DATA=0,UART_FIFO_OVF=1,UART_BUFFER_FULL=2,UART_FRAME_ERR=3,UART_PARITY_ERR=4,UART_BREAK=5;
constexpr int UART_SCLK_REF_TICK=1,UART_SCLK_APB=2,UART_DATA_8_BITS=8,UART_PARITY_DISABLE=0,UART_STOP_BITS_1=1,UART_HW_FLOWCTRL_DISABLE=0,UART_PIN_NO_CHANGE=-1;
#define pdMS_TO_TICKS(x) (x)
#define UART_CLKDIV_REG(x) (x)
#define UART_CONF0_REG(x) (x)
#define REG_READ(x) 0U
struct uart_event_t {int type;};
struct uart_config_t {unsigned baud_rate;int data_bits,parity,stop_bits,flow_ctrl,source_clk;};
static uint64_t now=0;
static std::atomic<bool> running{true},stopFlag{false};
static std::deque<uint8_t> incoming[3];static std::deque<uart_event_t> events[3];
static unsigned baudNow[3]={0,1000000,1000000},queueCapacity[3]={0,384,384};
static bool installed[3]={},shortWrite=false,waitFailure=false,lateError=false,saturate=false,initError=false,installFailure=false;
static bool rxEnabled[3]={};static unsigned installCalls=0;
static const char* esp_err_to_name(int code){return code==ESP_ERR_INVALID_STATE?"ESP_ERR_INVALID_STATE":"ESP_FAIL";}
static struct {unsigned getFreeHeap(){return 90000;}unsigned getMaxAllocHeap(){return 16000;}} ESP;
static int injectedType=-1;static unsigned failAbove=0;
static void advance(uint64_t us){now+=us;}
static uint32_t micros(){advance(1);return uint32_t(now);}
static uint32_t millis(){return uint32_t(now/1000);}
static void delayMicroseconds(unsigned n){advance(n);}
static void delay(unsigned n){advance(uint64_t(n)*1000);}
static void vTaskDelay(unsigned n){advance(uint64_t(n)*1000);}
static void vTaskDelete(void*){}
static void xSemaphoreTake(int,int){}static void xSemaphoreGive(int){}
static unsigned uxQueueSpacesAvailable(void* q){
 auto* queue=static_cast<std::deque<uart_event_t>*>(q);
 return unsigned(queueCapacity[queue==&events[1]?1:2]-queue->size());
}
static int xQueueReceive(void* q,uart_event_t* e,int){auto& a=*static_cast<std::deque<uart_event_t>*>(q);if(a.empty())return 0;*e=a.front();a.pop_front();return 1;}
static void xQueueReset(void* q){static_cast<std::deque<uart_event_t>*>(q)->clear();}
static int uart_flush_input(int p){incoming[p].clear();return ESP_OK;}
static int uart_write_bytes(int p,const char* bytes,size_t n){
 const int dest=p==1?2:1;
 incoming[dest].insert(incoming[dest].end(),bytes,bytes+n);
 if(injectedType>=0)events[dest].push_back({injectedType});
 if(failAbove&&baudNow[p]>failAbove)events[dest].push_back({UART_FRAME_ERR});
 if(saturate)while(events[dest].size()<queueCapacity[dest])events[dest].push_back({UART_DATA});
 advance(10000000ULL*n/baudNow[p]);return shortWrite?int(n)-1:int(n);
}
static int uart_wait_tx_done(int,int){return waitFailure?-1:ESP_OK;}
static int uart_read_bytes(int p,uint8_t* b,size_t,int){if(incoming[p].empty())return 0;*b=incoming[p].front();incoming[p].pop_front();return 1;}
static bool uart_is_driver_installed(int p){return installed[p];}
static void uart_driver_delete(int p){installed[p]=false;}
static int uart_disable_rx_intr(int p){if(lateError)events[p].push_back({UART_FRAME_ERR});return ESP_OK;}
static int uart_disable_intr_mask(int p,uint32_t){if(rxEnabled[p]&&lateError)events[p].push_back({UART_FRAME_ERR});rxEnabled[p]=false;return ESP_OK;}
static int uart_enable_rx_intr(int p){rxEnabled[p]=true;if(initError)events[p].push_back({UART_PARITY_ERR});return ESP_OK;}
static int uart_enable_intr_mask(int,uint32_t mask){assert(mask&UART_INTR_FRAM_ERR);return ESP_OK;}
static int uart_clear_intr_status(int,uint32_t){return ESP_OK;}
static void uart_get_baudrate(int p,uint32_t* b){*b=baudNow[p];}
static int uart_param_config(int p,const uart_config_t* c){baudNow[p]=c->baud_rate;return ESP_OK;}
static int uart_set_pin(int,int,int,int,int){return ESP_OK;}
static int uart_driver_install(int p,unsigned,int,unsigned length,void** queue,int){
 installCalls++;
 if(installFailure&&p==2)return -1;
 installed[p]=true;queueCapacity[p]=length;*queue=&events[p];if(initError)events[p].push_back({UART_PARITY_ERR});return ESP_OK;
}
static int uart_set_rx_full_threshold(int,unsigned){return ESP_OK;}
struct HardwareSerial {
 int p;void setRxBufferSize(unsigned){}void setClockSource(int){}
 void begin(unsigned b,int,int,int){baudNow[p]=b;}void setRxFIFOFull(unsigned){}void end(){}
 size_t write(const uint8_t* b,size_t n){return uart_write_bytes(p,reinterpret_cast<const char*>(b),n);}
 void flush(){}int available(){return int(incoming[p].size());}
 int read(){uint8_t b;return uart_read_bytes(p,&b,1,0)?b:-1;}
};
static HardwareSerial U1{1},U2{2};constexpr int UART1_TX=26,UART1_RX=25,UART2_TX=17,UART2_RX=16;
static int lock=0;static String statusText,errors;
static unsigned __builtin_popcount(unsigned v){unsigned n=0;while(v){n+=v&1U;v>>=1;}return n;}
static std::atomic<uint32_t> progressDone{0},progressTotal{0},progressEta{0},progressStart{0},progressElapsed{0},progressBaud{0},progressPhase{0};
static struct {template<class...T>void printf(const char*,T...){}void print(const char*){}} Serial;
#include "../RS485_Tester_V280/MeasurementCore.inc.h"
static void reset(){
 now=0;stopFlag=false;running=true;used=0;injectedType=-1;failAbove=0;
 shortWrite=waitFailure=lateError=saturate=initError=installFailure=false;installCalls=0;
 for(auto& value:rxEnabled)value=false;
 memset(uartFaults,0,sizeof(uartFaults));memset(uartQueueFull,0,sizeof(uartQueueFull));
 memset(bitHist,0,sizeof(bitHist));memset(posHist,0,sizeof(posHist));errors.clear();
 for(auto& q:incoming)q.clear();for(auto& q:events)q.clear();for(auto& value:installed)value=false;
 for(auto& value:uartOwned)value=false;for(auto& value:uartRxActive)value=false;
 uartInitError[0]=0;
 cfg={1000000,1000000,0,10,64,500,String("manual"),-1};cfg.native=true;cfg.raw=true;
 progressDone=0;progressTotal=20;progressStart=0;statusText="Start";
}
static String row(const Result& r){char buffer[400];formatRow(buffer,sizeof(buffer),r);return buffer;}
static void noPass(){for(size_t i=0;i<used;i++)assert(row(results[i]).find(",PASS\n")==std::string::npos);}
int main(){
 capacity=1024;results=static_cast<Result*>(calloc(capacity,sizeof(Result)));assert(results);
 reset();worker(nullptr);assert(used==20&&progressDone==20);
 for(size_t i=0;i<used;i++)assert(statsPassed(results[i].st)&&row(results[i]).find(",PASS\n")!=std::string::npos);
 for(int type:{UART_FIFO_OVF,UART_BUFFER_FULL,UART_FRAME_ERR,UART_PARITY_ERR,UART_BREAK}){
  reset();injectedType=type;worker(nullptr);noPass();assert(statusText.find("Testrate: 0")!=std::string::npos);
  for(size_t i=0;i<used;i++)assert(results[i].st.bad==1&&results[i].st.uart==1&&results[i].st.bits==0);
 }
 reset();saturate=true;worker(nullptr);noPass();assert(uartQueueFull[0]&&uartQueueFull[1]);
 for(size_t i=0;i<used;i++)assert(results[i].st.queue&&results[i].st.bad);
 reset();shortWrite=true;worker(nullptr);noPass();for(size_t i=0;i<used;i++)assert(results[i].st.txErrors);
 reset();waitFailure=true;worker(nullptr);noPass();
 reset();lateError=true;worker(nullptr);noPass();for(size_t i=0;i<used;i++)assert(results[i].st.invalid&&results[i].st.bad==0);
 reset();initError=true;worker(nullptr);assert(results[0].st.bad&&results[0].st.uart&&uartFaults[0][3]&&uartFaults[1][3]);
 reset();installFailure=true;worker(nullptr);assert(used==0&&!installed[1]&&!installed[2]&&statusText.find("uart_driver_install")!=std::string::npos);
 reset();installed[1]=true;worker(nullptr);assert(installed[1]&&statusText.find("driver already in use")!=std::string::npos);
 reset();cfg.mode="auto";cfg.confirm=10;failAbove=115200;progressTotal=320;worker(nullptr);
 assert(statusText.find("Testrate: 115200")!=std::string::npos);
 assert(installCalls==2);assert(sizeof(Result)<=96);
 for(size_t i=0;i<used;i++)if(results[i].baud>115200)assert(!statsPassed(results[i].st));
 reset();cfg.native=false;worker(nullptr);noPass();assert(row(results[0]).find(",UNVERIFIED\n")!=std::string::npos);
 reset();worker(nullptr);for(size_t i=0;i<used;i++)assert(statsPassed(results[i].st));
 reset();cfg.mode="auto";cfg.clock=1;cfg.fifo=32;cfg.buffer=8192;cfg.timeout=20;cfg.size=256;cfg.count=100;cfg.gap=500;cfg.raw=false;
 used=0;for(uint32_t baud:rates)for(unsigned d=0;d<2;d++)for(unsigned k=0;k<10;k++){
  Stats s;s.ok=10;s.monitored=true;results[used++]={baud,(uint8_t)d,(uint8_t)k,s};
 }
 statusText="Fertig.";progressDone=progressTotal=3200;assert(ttlReferenceValidLocked());
 uartFaults[0][2]=1;assert(!ttlReferenceValidLocked());uartFaults[0][2]=0;
 uartQueueFull[1]=1;assert(!ttlReferenceValidLocked());uartQueueFull[1]=0;
 results[0].st.invalid=true;assert(!ttlReferenceValidLocked());results[0].st.invalid=false;
 results[0].st.uart=1;assert(!ttlReferenceValidLocked());results[0].st.uart=0;
 results[0].st.txErrors=1;assert(!ttlReferenceValidLocked());results[0].st.txErrors=0;
 results[0].st.monitored=false;assert(!ttlReferenceValidLocked());
 puts("PASS: actual measurement core: clean traffic, all UART error types, queue saturation, TX failures, initialization/tail errors, automatic boundaries, legacy UNVERIFIED, clean retry and TTL validation.");
 free(results);
}

