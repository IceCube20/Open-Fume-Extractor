#pragma once
#include "NodeCliProtocol.h"
#define OFE_NODE_CLI_TYPE MODULE_FAN_IO_PRO
static bool node_cli_busy() { return fw_update_active || Update.isRunning(); }
static bool node_cli_active() { return output_enabled || io_output_mask; }
static void node_cli_details(ofe_node_cli::Text& text) { text.add("output=%u power=%u/1000 RPM=%u fault=0x%04X\ninputs=0x%04X outputs=0x%04X\n",unsigned(output_enabled),unsigned(output_power),unsigned(fan_rpm),unsigned(fault_mask),unsigned(io_input_mask),unsigned(io_output_mask)); }
static void node_cli_faults(ofe_node_cli::Text& text) {
  ofe_node_faults::output(text,3,fault_mask);
}
#include "OfeNodeCliModule.inc.h"
