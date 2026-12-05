#include <cassert>
#include <iostream>
#include <string>
#include "MasterResetReason.h"
esp_reset_reason_t fake_reset_reason = ESP_RST_UNKNOWN;
struct Text {
  std::string value;
  void operator+=(const char* s) { value += s; }
  void operator+=(char c) { value += c; }
  void operator+=(unsigned n) { value += std::to_string(n); }
};
int main() {
  const char* names[] = {"UNKNOWN","POWERON","EXTERNAL","SOFTWARE","PANIC",
    "INT_WATCHDOG","TASK_WATCHDOG","WATCHDOG","DEEPSLEEP","BROWNOUT",
    "SDIO","USB","JTAG","EFUSE","POWER_GLITCH","CPU_LOCKUP"};
  for(unsigned code=0;code<16;++code) {
    fake_reset_reason=static_cast<esp_reset_reason_t>(code);
    for(unsigned read=0;read<100;++read) {
      Text text; text += "{\"uptime_ms\":123"; ofe_reset::appendJson(text); text += '}';
      assert(text.value=="{\"uptime_ms\":123,\"reset_reason\":"+std::to_string(code)+
        ",\"reset_reason_name\":\""+names[code]+"\"}");
      std::cout << text.value << '\n';
    }
  }
  fake_reset_reason=static_cast<esp_reset_reason_t>(97);
  assert(std::string(ofe_reset::name(fake_reset_reason))=="UNKNOWN");
  Text unknown; ofe_reset::appendJson(unknown);
  assert(unknown.value==",\"reset_reason\":97,\"reset_reason_name\":\"UNKNOWN\"");
}
