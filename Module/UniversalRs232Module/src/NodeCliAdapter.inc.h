#pragma once
#include "NodeCliProtocol.h"
#define OFE_NODE_CLI_TYPE MODULE_UNIVERSAL_RS232
static bool node_cli_busy() { return fw_update_active || Update.isRunning(); }
static bool node_cli_active() { return profile_output_enabled_active(); }
static void node_cli_details(ofe_node_cli::Text& text) { text.add("local=%s output=%u entities=%u fault=0x%04X\n",local_device_online_now(millis())?"online":"offline",unsigned(profile_output_enabled_active()),unsigned(profile_entity_count),unsigned(fault_mask)); }
static void node_cli_faults(ofe_node_cli::Text& text) {
  ofe_node_faults::output(text,7,fault_mask);
}
#include "OfeNodeCliModule.inc.h"
