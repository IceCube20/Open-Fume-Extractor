#pragma once
#include "NodeCliProtocol.h"
#define OFE_NODE_CLI_TYPE MODULE_JBC_BUS
static bool node_cli_busy() { return fw_update_active || Update.isRunning(); }
static bool node_cli_active() { return work_mask != 0; }
static void node_cli_details(ofe_node_cli::Text& text) { text.add("work=0x%02X stand=0x%02X flags=0x%02X station-error=0x%04X\n",unsigned(work_mask),unsigned(stand_mask),unsigned(fast_flags),unsigned(stat_error)); }
static void node_cli_faults(ofe_node_cli::Text& text) {
  ofe_node_faults::link(text,last_master_ms && uint32_t(millis()-last_master_ms)<=OFE_STATUS_LED_MASTER_TIMEOUT_MS,(fast_flags & FAST_FLAG_CONNECTED)!=0);
  text.add("JBC flags: 0x%02X pending-error=%u\n",unsigned(fast_flags),unsigned((fast_flags & FAST_FLAG_ERROR_PENDING)!=0));
  text.add("FAE error mask supplied by MCU:\n");ofe_node_faults::output(text,1,stat_error);
}
#include "OfeNodeCliModule.inc.h"
