#include "../../../OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src/MqttTlsPolicy.h"
#include <cassert>
#include <cstring>

bool mqtt_tls_enabled=false,mqtt_tls_verify_enabled=false,mqtt_client_tls_active=false,copy_ok=true;
int mqtt_last_state=0;
String ca;
char mqtt_host[]="broker.test";
unsigned mqtt_port=8883;
void mqtt_callback(char*,uint8_t*,unsigned){}
bool mqtt_copy_ca(String& target){if(!copy_ok)return false;target=ca;return true;}
struct Plain {} mqtt_plain_client;
struct Tls {
  const char* ca=nullptr;
  unsigned stops=0,certs=0;
  bool stopped=false;
  void stop(){++stops;stopped=true;}
  void setCACert(const char* value){assert(stopped);ca=value;++certs;stopped=false;}
  // Deliberately no setInsecure(): adding an unchecked path breaks this build.
} mqtt_tls_client;
struct {
  unsigned tls=0,plain=0,servers=0;
  void setClient(Tls&){++tls;}
  void setClient(Plain&){++plain;}
  void setServer(const char* host,unsigned port){assert(!strcmp(host,"broker.test")&&port==8883);++servers;}
  void setCallback(decltype(&mqtt_callback)){}
  void setBufferSize(unsigned n){assert(n==16384);}
  void setSocketTimeout(unsigned n){assert(n==2);}
  void setKeepAlive(unsigned n){assert(n==15);}
} mqtt_client;
#include "generated_mqtt_tls.inc.h"
int main(){
  assert(mqtt_configure_client());
  assert(mqtt_client.plain==1&&!mqtt_tls_verify_enabled&&!mqtt_client_tls_active);
  mqtt_tls_enabled=true;
  assert(!mqtt_configure_client());
  assert(mqtt_last_state==ofe_mqtt_tls::MissingCa&&mqtt_client.tls==0&&mqtt_client.servers==1);
  ca=String("-----BEGIN CERTIFICATE-----first-----END CERTIFICATE-----");
  assert(mqtt_configure_client());
  assert(mqtt_tls_verify_enabled&&mqtt_client_tls_active&&mqtt_client.tls==1);
  const char* borrowed=mqtt_tls_client.ca;
  ca=String("-----BEGIN CERTIFICATE-----changed-by-web-----END CERTIFICATE-----");
  assert(!strcmp(borrowed,"-----BEGIN CERTIFICATE-----first-----END CERTIFICATE-----"));
  assert(mqtt_configure_client());
  assert(!strcmp(mqtt_tls_client.ca,ca.c_str()));
  copy_ok=false;assert(!mqtt_configure_client());assert(!mqtt_tls_verify_enabled);
  copy_ok=true;ca=String("broken");assert(!mqtt_configure_client());
  mqtt_tls_enabled=false;assert(mqtt_configure_client());
  assert(!mqtt_tls_verify_enabled&&!mqtt_client_tls_active&&mqtt_client.plain==2);
  puts("PASS: actual MQTT client setup: plain/TLS transitions, required CA, no unchecked fallback, stable borrowed CA across web edits, snapshot failure rejected, unchanged socket settings");
}
