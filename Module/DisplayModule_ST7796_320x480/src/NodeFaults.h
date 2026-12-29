#pragma once
#include "NodeCliProtocol.h"
namespace ofe_node_faults {
inline void output(ofe_node_cli::Text& text,uint8_t type,uint16_t mask) {
  text.add("Raw fault mask: 0x%04X (not filtered by MCU alarm policy)\n",unsigned(mask));
  if(!mask){text.add("No active fault bits\n");return;}
  const bool jbc=type==1,bridge=type==7||type==8;
  uint16_t known=0;
  auto addFault=[&](uint16_t flag,const char* name){known|=flag;if(mask&flag)text.add("0x%04X %s\n",unsigned(flag),name);};
  if(jbc) {
    addFault(1,"Filter lifetime expired");addFault(2,"Filter lifetime ending");addFault(4,"Filter clogged");
    addFault(8,"Filter almost clogged");addFault(16,"Filter missing");addFault(32,"Cover open");addFault(64,"Blower damaged");
    addFault(0x100,"Valve error");addFault(0x200,"Aux overcurrent");addFault(0x400,"Pedal error");
    addFault(0x800,"FAE system error");addFault(0x1000,"FAE system error 2");
  }else{
    addFault(1,type==5?"Weller device bus disconnected":bridge?"Local device bus inactive":"No speed feedback");
    addFault(2,"Filter warning");addFault(4,"Filter full");addFault(8,"Filter missing");addFault(16,"Sensor fault");
    addFault(0x100,"No speed feedback");addFault(0x200,"MCU timeout");addFault(0x400,"RPM below configured minimum");
    if(bridge){addFault(0x800,"Repeated response timeouts");addFault(0x1000,"Repeated checksum errors");addFault(0x2000,"Repeated Modbus exceptions");}
  }
  if(mask&~known)text.add("0x%04X Unknown/reserved bits\n",unsigned(mask&~known));
}
inline void link(ofe_node_cli::Text& text,bool mcu_online,bool local_online) {
  text.add("MCU link: %s\nLocal device link: %s\n",mcu_online?"online":"offline",local_online?"online":"offline");
}
} // namespace ofe_node_faults
