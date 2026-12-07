#pragma once
#include "OfeStatusLed.h"
#include "OfeConnectionMonitor.h"

inline OfeLedEvent ofe_connection_event(const ofe_connection::Policy& policy, uint32_t now,
    bool connected, bool output_active, bool work_active, uint16_t faults,
    uint16_t connection_fault, uint16_t warning_faults, uint16_t timeout_fault = 0) {
  const bool required = policy.required(now), monitor = policy.enabled(now);
  if (required && (!connected || (faults & connection_fault))) return OFE_LED_EVENT_CRITICAL;
  uint16_t visible = faults;
  if (!required && !monitor) visible &= uint16_t(~connection_fault);
  if (!connected || !monitor) visible &= uint16_t(~timeout_fault);
  if (visible) return (visible & uint16_t(~warning_faults)) ? OFE_LED_EVENT_CRITICAL : OFE_LED_EVENT_WARNING;
  if (work_active) return OFE_LED_EVENT_WORK_ACTIVE;
  if (output_active) return OFE_LED_EVENT_EXTRACTOR_ON;
  return connected ? OFE_LED_EVENT_DEVICE_ONLINE : (monitor ? OFE_LED_EVENT_WARNING : OFE_LED_EVENT_OFF);
}
