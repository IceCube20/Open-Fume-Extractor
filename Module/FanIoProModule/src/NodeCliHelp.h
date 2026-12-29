#pragma once
#include "NodeCliProtocol.h"
namespace ofe_node_cli_help {
constexpr char Header[] = "\nOpen Fume Extractor CLI\n======================\n";
constexpr char Target[] = "Target: %s\n\n";
constexpr char Entry[] = "%-24s %s\n";
inline void begin(ofe_node_cli::Text& out, const char* target) { out.add("%s", Header); out.add(Target, target); }
inline void entry(ofe_node_cli::Text& out, const char* command, const char* description) { out.add(Entry, command, description); }
inline void basic(ofe_node_cli::Text& out, const char* target) {
  begin(out, target);
  entry(out,"help","Show this help");
  entry(out,"info","Firmware and identity");
  entry(out,"resetinfo","Last reset and retained boot count");
  entry(out,"crash","Stored core dump; web: crash download");
  entry(out,"faults","Decode active fault/link state");
  entry(out,"status","Show node status");
  entry(out,"heap","Show memory diagnostics");
  entry(out,"tasks","Executor and stack reserve");
  entry(out,"busdiag","Show OFE bus counters");
  entry(out,"reboot","Show restart confirmation hint");
  entry(out,"reboot confirm","Restart when updates/outputs are idle");
}
} // namespace ofe_node_cli_help
