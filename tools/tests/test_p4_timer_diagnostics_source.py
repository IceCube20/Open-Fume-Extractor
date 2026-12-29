"""Keep the P4 watchdog observer separate from UI policy and watchdog feeding."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
DISPLAY = ROOT/'Module/DisplayModule_P4_800x480'


class P4TimerDiagnosticsSourceTests(unittest.TestCase):
    def test_isr_has_no_logging_allocation_or_rtos_waits(self):
        text = (DISPLAY/'src/OfeP4TimerDiagnostics.cpp').read_text()
        isr = text.split('static bool onAlarm(', 1)[1].split('int32_t begin(', 1)[0]
        for forbidden in ('Serial.', 'debug_', 'malloc(', 'new ', 'delay(', 'vTask', 'xTask', 'Semaphore', 'portENTER'):
            self.assertNotIn(forbidden, isr)
        self.assertIn('event->count_value + kPeriodUs', isr)
        self.assertIn('esp_timer_get_time()', isr)
        self.assertIn('publish(retained, sequence, sample)', isr)

    def test_storage_and_priority_are_explicit(self):
        text = (DISPLAY/'src/OfeP4TimerDiagnostics.cpp').read_text()
        self.assertIn('COREDUMP_NOINIT_ATTR Journal retained', text)
        self.assertIn('GPTIMER_CLK_SRC_XTAL', text)
        self.assertIn('config.intr_priority = 1', text)
        self.assertIn('have_previous = read(retained, previous_boot)', text)
        self.assertNotIn('ESP_ERROR_CHECK', text)
        for forbidden in ('wdt_feed', 'wdt_reset', 'wdt_disable', 'esp_task_wdt', 'esp_restart', 'Preferences'):
            self.assertNotIn(forbidden, text)

    def test_tick_hooks_only_increment_their_own_word(self):
        text = (DISPLAY/'src/OfeP4TimerDiagnostics.cpp').read_text()
        hooks = text.split('static void IRAM_ATTR tick0()', 1)[1].split('static bool onAlarm(', 1)[0]
        self.assertEqual(hooks.count('__atomic_store_n'), 2)
        for forbidden in ('esp_timer', 'gptimer', 'portENTER', 'printf', 'malloc', 'xTask'):
            self.assertNotIn(forbidden, hooks)

    def test_cli_is_manual_and_not_under_gui_lock(self):
        text = (DISPLAY/'DisplayModule_P4_800x480.ino').read_text(encoding='utf-8-sig')
        cli = text.split('static void serial_cli_execute(char* command) {', 1)[1]
        gated = cli.split('const bool ui_diagnostic =', 1)[1].split('OfeDisplayGuiTask::DiagnosticLock', 1)[0]
        self.assertNotIn('timerdiag', gated)
        for command in ('timerdiag', 'timerdiag previous', 'timerdiag reset'):
            self.assertIn(f'!strcmp(command, "{command}")', cli)
        self.assertEqual(text.count('ofe_p4_timer_diag::begin('), 1)
        setup = text.split('void setup() {', 1)[1].split('void loop() {', 1)[0]
        self.assertLess(setup.index('const bool display_ok = gfx->begin()'), setup.index('ofe_p4_timer_diag::begin('))
        loop = text.split('void loop() {', 1)[1]
        self.assertNotIn('timer_diag', loop)


if __name__ == '__main__':
    unittest.main()
