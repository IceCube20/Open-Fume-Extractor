#pragma once
#include "NodeCliWebUi.h"
#include "NodeCliSupport.h"
#if WEB_ENABLE
static void web_handle_node_cli() {
  String html;
  web_shell_begin(html,"CLI",web_text("Diagnose","Diagnostics"),"cli");
  html+=ofe_node_cli_web::HTML;
  html+=F("<script>window.ofeCliGerman=");html+=web_is_german()?F("true"):F("false");
  html+=F(";</script><script>");html+=ofe_node_cli_web::JS;html+=F("</script>");
  web_shell_end(html);
  web.send(200,"text/html; charset=utf-8",html);
}
static void web_handle_node_cli_nodes() {
  MasterReadScope scope;
  if (!scope) {web.send(503,"text/plain","Snapshot busy");return;}
  const auto& nodes=master_read_registry();
  String json=F("[{\"addr\":0,\"name\":\"MCU\",\"online\":true,\"supported\":true,\"diagnostics_supported\":true}");
  for (uint8_t i=0;i<nodes.count();++i) {
    const auto& m=nodes.at(i);
    const bool supported=ofe_node_cli::supported(m.type,m.fw_major,m.fw_minor,m.fw_patch,m.caps);
    json+=F(",{\"addr\":");json+=m.addr;
    json+=F(",\"name\":\"");json+=json_escape(module_display_name(m).c_str());json+=F("\",\"online\":");json+=m.online?F("true"):F("false");
    json+=F(",\"supported\":");json+=supported?F("true"):F("false");
    json+=F(",\"output_capacity\":");json+=unsigned(ofe_node_cli::outputCapacity(m.type));
    json+=F(",\"diagnostics_supported\":");json+=ofe_node_cli::diagnosticsSupported(m.type,m.fw_major,m.fw_minor,m.fw_patch,m.caps)?F("true"):F("false");json+='}';
  }
  json+=']';web.send(200,"application/json; charset=utf-8",json);
}
static void web_handle_node_cli_page() {
  if (web.args()>8) {web.send(400,"text/plain","Too many arguments");return;}
  uint32_t addr=0,id=0,offset=0;
  const String command=web.arg("command");
  const String addr_text=web.arg("addr"),id_text=web.arg("id"),offset_text=web.arg("offset");
  if (command.length()>ofe_node_cli::MaxCommand || command.length()!=strlen(command.c_str()) ||
      addr_text.length()!=strlen(addr_text.c_str()) || id_text.length()!=strlen(id_text.c_str()) || offset_text.length()!=strlen(offset_text.c_str()) ||
      !ofe_node_cli::parseUnsigned(addr_text.c_str(),254,addr,0) ||
      !ofe_node_cli::parseUnsigned(id_text.c_str(),UINT32_MAX,id) || !id ||
      !ofe_node_cli::parseUnsigned(offset_text.c_str(),ofe_node_cli::MaxMcuOutput-1,offset)) {
    web.send(400,"application/json","{\"ok\":false,\"error\":\"INVALID\"}");return;
  }
  ofe_node_cli::Page page;
  master_cmd_node_cli(uint8_t(addr),id,uint16_t(offset),command.c_str(),page);
  String json=F("{\"ok\":");json+=page.error==ofe_node_cli::Ok?F("true"):F("false");
  json+=F(",\"error\":\"");json+=ofe_node_cli::errorName(page.error);json+=F("\",\"id\":");json+=id;
  json+=F(",\"offset\":");json+=offset;json+=F(",\"total\":");json+=page.total;
  json+=F(",\"count\":");json+=page.count;
  json+=F(",\"text\":\"");json+=json_escape(page.text);json+=F("\"}");
  const int status=page.error==ofe_node_cli::Ok?200:page.error==ofe_node_cli::Busy?429:page.error==ofe_node_cli::Timeout?504:409;
  web.send(status,"application/json; charset=utf-8",json);
}
#endif
