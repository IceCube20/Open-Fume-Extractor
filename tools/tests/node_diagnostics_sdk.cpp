#include "NodeDiagnostics.h"
#include "NodeFaults.h"
static OfeNodeDiagnostics diagnostics;
void exercise_node_diagnostics_sdk() {
  diagnostics.begin("SDK-header-check",1);
  char text[1024];
  diagnostics.command("crash",text,sizeof(text));
  diagnostics.command("resetinfo",text,sizeof(text));
  diagnostics.command("crash read 12345678 0",text,sizeof(text));
  ofe_node_cli::Text out(text,sizeof(text));ofe_node_faults::output(out,7,0x0801);
}
