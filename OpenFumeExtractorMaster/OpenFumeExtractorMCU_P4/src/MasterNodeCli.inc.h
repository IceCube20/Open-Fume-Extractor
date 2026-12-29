#pragma once
#include "BoundedCliPrint.h"
#if defined(CONFIG_IDF_TARGET_ESP32P4)
static constexpr size_t MCU_CLI_OUTPUT_CAPACITY = ofe_node_cli::MaxMcuOutput;
#else
static constexpr size_t MCU_CLI_OUTPUT_CAPACITY = 4096;
#endif
static ofe_node_cli::BasicSession<MCU_CLI_OUTPUT_CAPACITY, true> mcu_node_cli_session;
static void mcu_node_cli_execute(const char* command, char* output, size_t capacity) {
  BoundedCliPrint out(output, capacity);
  if (!master_cli_query(command, out)) out.println(F("Command not available in web CLI; type help for supported queries."));
  out.finish();
}
static bool mcu_node_cli_page(uint32_t id,uint16_t offset,const char* command,ofe_node_cli::Page& page) {
  uint8_t request[7+ofe_node_cli::MaxCommand]={ofe_node_cli::Version},response[jbc_rs485::MAX_PAYLOAD]={};
  char normalized[ofe_node_cli::MaxCommand+1]={};
  if (!id || (offset==0 && !ofe_node_cli::normalize(command,normalized)) || (offset && command && command[0])) {page.error=ofe_node_cli::Invalid;return false;}
  ofe_node_cli::put32(request+1,id);ofe_node_cli::put16(request+5,offset);
  const size_t count=offset==0?strlen(normalized):0;
  memcpy(request+7,normalized,count);
  const uint8_t length=mcu_node_cli_session.handle(request,7+count,millis(),false,mcu_node_cli_execute,response);
  if (!ofe_node_cli::decode(response,length,id,offset,page,MCU_CLI_OUTPUT_CAPACITY,false)) page.error=ofe_node_cli::Invalid;
  return page.error==ofe_node_cli::Ok;
}
