#pragma once
#include <stdint.h>
#include <stddef.h>
namespace ofe_node_cli {
// Node CLI v1: displays have a larger bounded diagnostic snapshot.
inline size_t outputCapacity(uint8_t type) { return type == 6 ? 8192U : 1024U; }
inline bool diagnosticsSupported(uint8_t type,uint8_t major,uint8_t minor,uint8_t patch,uint32_t caps) {
  const uint32_t version=uint32_t(major)<<16|uint32_t(minor)<<8|patch;
  uint32_t minimum=0;
  switch(type) {
    case 1:minimum=0x01014FU;break;
    case 2:minimum=0x01015AU;break;
    case 3:minimum=0x010155U;break;
    case 5:minimum=0x01015DU;break;
    case 6:minimum=(caps&(1UL<<28))?0x010037U:(caps&(1UL<<27))?0x01004AU:(caps&(1UL<<23))?0x01045EU:0x010440U;break;
    case 7:minimum=0x010059U;break;
    case 8:minimum=0x01004CU;break;
    case 9:minimum=0x01015FU;break;
    default:return false;
  }
  return version>=minimum;
}
// Stable OFE type/capability values. A version gate avoids sending unknown
// commands to older nodes; keep this shared by the scheduler and web list.
inline bool supported(uint8_t type,uint8_t major,uint8_t minor,uint8_t patch,uint32_t caps) {
  const uint32_t version=uint32_t(major)<<16|uint32_t(minor)<<8|patch;
  uint32_t minimum=0;
  switch(type){
    case 1:minimum=0x01014EU;break; // JBC FAE 1.1.78
    case 2:minimum=0x010158U;break; // Fan/IO 1.1.88 already has the transport
    case 3:minimum=0x010154U;break; // Fan/IO Pro 1.1.84
    case 5:minimum=0x01015CU;break; // Weller 1.1.92
    case 6:
      minimum=(caps&(1UL<<28))?0x010035U: // P4 1.0.53
              (caps&(1UL<<27))?0x010048U: // ST7796 1.0.72
              (caps&(1UL<<23))?0x01045CU: // S3 RGB 1.4.92
                                      0x01043EU; // 320x480 1.4.62
      break;
    case 7:minimum=0x010058U;break; // Universal 1.0.88
    case 8:minimum=0x01004BU;break; // Modbus 1.0.75
    case 9:minimum=0x01015EU;break; // JBC USB 1.1.94
    default:return false;
  }
  return version>=minimum;
}
} // namespace ofe_node_cli
