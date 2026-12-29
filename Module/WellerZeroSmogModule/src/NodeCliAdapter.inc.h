#pragma once
#include "NodeCliProtocol.h"
#define OFE_NODE_CLI_TYPE MODULE_WELLER_ZERO_SMOG
static bool node_cli_busy() { return fw_update_active || Update.isRunning(); }
static bool node_cli_active() { return output_enabled || io_output_mask; }
static void node_cli_details(ofe_node_cli::Text& text) { text.add("output=%u IO=0x%04X fault=0x%04X\n",unsigned(output_enabled),unsigned(io_output_mask),unsigned(fault_mask)); }
static void node_cli_faults(ofe_node_cli::Text& text) {
  ofe_node_faults::output(text,5,fault_mask);
}
#include "OfeNodeCliModule.inc.h"
