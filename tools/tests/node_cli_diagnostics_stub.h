#pragma once
#include "NodeFaults.h"
namespace ofe_node_diag {
inline bool handles(const char* command){return !strcmp(command,"resetinfo")||!strcmp(command,"crash")||!strncmp(command,"crash ",6);}
}
static struct {
  bool command(const char* command,char* output,size_t capacity) {
    if(!ofe_node_diag::handles(command))return false;
    snprintf(output,capacity,"Diagnostic query: %s\n",command);return true;
  }
}node_diagnostics;
