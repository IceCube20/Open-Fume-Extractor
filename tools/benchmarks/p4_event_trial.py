"""Pure transforms and source pins for the conservative P4 event experiment."""
import hashlib
from pathlib import Path

REVIEWED_LVGL = {
    'core/lv_obj.c': '09aac6bfd3f15c627e615c69033882786af4108ad3bc43b3f6033d0e984c984d',
    'core/lv_obj_event.c': '2e67b7d44ef2b947c26736f0b74af1e9c840020f5037ce4d40d44d954ea7e000',
    'widgets/label/lv_label.c': '7b0eb4b14e3aa2beb99c1a51bac5adc55998233d7ddd4b196184338426153525',
    'misc/lv_event.c': '7d6e09b98065ffab2c3a9ce6aace97ba08a88deab78eb39c76edee09fe348a2a',
}


def verify_lvgl():
    folder = Path.home() / 'Documents/Arduino/libraries/lvgl/src'
    for name, expected in REVIEWED_LVGL.items():
        if hashlib.sha256((folder / name).read_bytes()).hexdigest() != expected:
            raise ValueError('Review no-op event semantics before building: ' + name)


EVENT_CLI = '''else if (!strcmp(command, "p4events") || !strncmp(command, "p4events ", 9)) {
    const char* argument = command + 8;
    while (*argument == ' ' || *argument == '\\t') ++argument;
    if (*argument) {
      if (strcmp(argument, "on") && strcmp(argument, "off")) {
        debug_println("Usage: p4events [on|off]"); return;
      }
      if (!status.developer_mode || display_benchmark.active || fw_update_active || status.update_active) {
        debug_println("P4 EVENTS: finish benchmark/update; developer mode required"); return;
      }
      if (!gfx || !gfx->syncDrain()) { debug_println("P4 EVENTS: RGB acquisition failed"); return; }
      ofe_p4_events::select(!strcmp(argument, "on"));
      ofe_p4_events::reset();
    }
    debug_printf("P4 EVENTS selection=%s (RAM only); no-op notifications only\\n",
      ofe_p4_events::enabled() ? "on" : "off");
  }
  '''


def patch_event_source(source):
    def once(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError('P4 event anchor changed: ' + old[:100])
        source = source.replace(old, new, 1)

    once('#define OFE_MODULE_FW_PATCH 35', '#define OFE_MODULE_FW_PATCH 37')
    once('#define OFE_MODULE_FW_SUFFIX "RC-PhaseTrial"', '#define OFE_MODULE_FW_SUFFIX "RC-EventTrial"')
    once('#include <Arduino.h>', '#include <Arduino.h>\n#include <esp_system.h>\n#include "src/P4EventTrial.h"')
    once('static bool p4_timing_enabled = true;', 'static bool p4_timing_enabled = false;')
    once('static void process_display_ui_once() {', 'static void process_display_ui_once() {\n  ofe_p4_events::bindGui();')
    once(' || !strcmp(command, "rgbbench");',
         ' || !strcmp(command, "rgbbench") || !strcmp(command, "p4events") || !strncmp(command, "p4events ", 9);')
    once('else if (!strcmp(command, "rgbbench")) {', EVENT_CLI + 'else if (!strcmp(command, "rgbbench")) {')
    once('static void display_benchmark_reset_counters(uint32_t now) {',
         'static void display_benchmark_reset_counters(uint32_t now) {\n  ofe_p4_events::reset();')
    once('    ofe_p4_timing::begin(p4_timing_enabled);',
         '    ofe_p4_timing::begin(p4_timing_enabled);\n    ofe_p4_events::begin();')
    once('  ofe_p4_timing::recorder().stop();\n  if (!display_benchmark.active)',
         '  ofe_p4_timing::recorder().stop();\n  ofe_p4_events::end();\n  if (!display_benchmark.active)')
    once('  p4_timing_report();', '''  p4_timing_report();
  const auto events = ofe_p4_events::stats();
  debug_printf("P4 EVENTS: enabled=%u examined=%u skipped=%u forwarded=%u\\n",
    (unsigned)ofe_p4_events::enabled(), (unsigned)events.examined,
    (unsigned)events.skipped, (unsigned)events.forwarded);''')
    once('  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;\n  debug_printf("HEAP internal',
         '  debug_printf("P4 RESET: reason=%d\\n", (int)esp_reset_reason());\n'
         '  const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;\n  debug_printf("HEAP internal')
    once('  serial_console_begin();', '  serial_console_begin();\n'
         '  debug_printf("P4 RESET: reason=%d; P4 EVENTS default=off\\n", (int)esp_reset_reason());')
    return source


def patch_event_wrapper(wrapper):
    old = '''OFE_PHASE_WRAP(lv_result_t, lv_obj_send_event,
  (lv_obj_t* obj, lv_event_code_t event, void* parameter), (obj, event, parameter), Events)'''
    if wrapper.count(old) != 1:
        raise ValueError('Original LVGL event wrapper changed')
    return wrapper.replace(old, '#include "P4EventFastPath.inc.h"', 1)
