"""Locate controls remain UID-addressed, authenticated and backward compatible."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'


class ModuleLocateSource(unittest.TestCase):
    def test_all_module_receivers_and_shared_headers(self):
        modules = list((ROOT / 'Module').glob('*/*.ino'))
        self.assertEqual(len(modules), 11)
        for ino in modules:
            source = ino.read_text(encoding='utf-8-sig')
            self.assertIn('CAP_MODULE_LOCATE |', source, ino.stem)
            locate=source.split('req.cmd == CMD_LOCATE_SYNC',1)[1].split('return;',1)[0]
            self.assertIn('req.src == ADDR_MASTER',locate,ino.stem)
            self.assertIn('ofe_status_leds.syncLocate',locate,ino.stem)
            self.assertLess(source.index('req.cmd == CMD_LOCATE_SYNC'), source.index('req.cmd == CMD_LED_SYNC'))
            for name in ('OfeModuleLocate.h',):
                self.assertEqual((ino.parent / 'src' / name).read_bytes(), (SRC / name).read_bytes())

    def test_authenticated_uid_command_and_no_persistence(self):
        server = (SRC / 'WebServer.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('web.on("/module/locate", HTTP_POST, [](){ if (web_require_auth()) web_handle_module_locate(); });', server)
        controls = (SRC / 'WebControls.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('master_cmd_set_module_locate(uid, enabled == "1")', controls)
        queue = (SRC / 'MasterCommandQueue.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('scheduler.setModuleLocate(r.qw1, r.flag1)', queue)
        scheduler = (SRC / 'MasterScheduler.cpp').read_text(encoding='utf-8-sig')
        block = scheduler.split('bool MasterScheduler::setModuleLocate(', 1)[1].split('\n}\n', 1)[0]
        self.assertNotIn('Preferences', block)
        self.assertIn('rec.uid != uid', block)

    def test_wifi_displays_and_distinct_wire_command(self):
        wifi = (SRC / 'MasterDisplayWifi.cpp').read_text(encoding='utf-8-sig')
        self.assertIn('frame.cmd==CMD_LOCATE_SYNC', wifi)
        bus = (SRC / 'bus/Rs485PeripheralBus.h').read_text(encoding='utf-8-sig')
        self.assertIn('CMD_LOCATE_SYNC = 0x15', bus)
        self.assertIn('CAP_MODULE_LOCATE = 1UL << 30', bus)
        connection = (SRC / 'OfeConnectionMonitor.h').read_text()
        self.assertIn('SYNC_BYTES = 8 + MAP_BYTES * 2', connection)

    def test_toggle_button_and_virtual_evt_both_pages(self):
        web = (SRC / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
        self.assertIn('aria-pressed="${active}"', web)
        self.assertIn('module-list-actions">${moduleLocateButton(m)}', web)
        self.assertIn('!moduleLocateSaving', web)
        for name in ('WebStatus.inc.h', 'WebDiagnostics.inc.h'):
            source = (SRC / name).read_text(encoding='utf-8-sig')
            self.assertIn("case 14:return {c:'#0024ff',kind:'bluewhiteblink',period:600", source)

    def test_all_displays_use_gui_popup_and_wake_backlight(self):
        canonical = ROOT / 'Module/DisplayModule_800x480/src/OfeDisplayLocate.h'
        for ino in (ROOT / 'Module').glob('DisplayModule*/*.ino'):
            source = ino.read_text(encoding='utf-8-sig')
            self.assertIn('display_locate.tick(millis()', source)
            self.assertIn('Dieses Display wird gesucht.', source)
            self.assertIn('display_locate.active() || !have_drawn_status', source)
            self.assertIn('display_locate.publish(ofe_status_leds.moduleEvent() == OFE_LED_EVENT_LOCATE', source)
            self.assertEqual((ino.parent / 'src/OfeDisplayLocate.h').read_bytes(), canonical.read_bytes())


if __name__ == '__main__':
    unittest.main()
