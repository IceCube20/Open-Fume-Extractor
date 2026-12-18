"""Check live rotation's task ownership, wire extension and all entry points."""
import ast
import json
from pathlib import Path
import shutil
import subprocess
import unittest
from tools.tests.display_ui_invariants import function
from tools.tests.check_module_ota_native import block

ROOT = Path(__file__).resolve().parents[2]
DISPLAYS = ('DisplayModule_320x480', 'DisplayModule_ST7796_320x480', 'DisplayModule_800x480', 'DisplayModule_P4_800x480')
MCUS = ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE')


class DisplayOrientationTests(unittest.TestCase):
    def test_helpers_are_shared_and_changes_are_gui_only(self):
        for filename in ('OfeDisplayOrientation.h', 'OfeDisplayOrientationSettings.inc.h', 'OfeDisplayOrientationRuntime.inc.h'):
            copies = [(ROOT/'Module'/name/'src'/filename).read_bytes() for name in DISPLAYS]
            self.assertTrue(all(copy == copies[0] for copy in copies))
        for name in DISPLAYS:
            source = (ROOT/'Module'/name/(name+'.ino')).read_text()
            runtime = (ROOT/'Module'/name/'src/OfeDisplayOrientationRuntime.inc.h').read_text()
            handler = function(source, 'handle_display_settings')
            self.assertIn('request_display_rotation(req.payload[6])', handler)
            self.assertNotIn('apply_pending_display_rotation', handler)
            self.assertIn('apply_pending_display_rotation()', function(source, 'process_display_ui_once'))
            self.assertNotIn('ESP.restart', runtime)
            self.assertNotIn('lv_display_set_buffers(', runtime)
            self.assertLess(runtime.index('render_sync_drain()'), runtime.index('display_orientation.activate(degrees)'))
            self.assertLess(runtime.index('lv_display_set_render_mode'), runtime.index('lv_obj_invalidate(lv_screen_active())'))
            self.assertLess(runtime.index('lv_obj_invalidate(lv_screen_active())'), runtime.index('lv_refr_now(lvgl_disp)'))
            self.assertLess(runtime.index('display_orientation.finish()'), runtime.index('apply_backlight()'))
            self.assertIn('ui_system_rotation', source)
            self.assertIn('OfeDisplayOrientation::valid(req.payload[6])', handler)
            self.assertIn('resp.payload[7] = display_orientation.selected()', function(source, 'send_display_settings_response'))
            telemetry = function(source, 'send_telemetry')
            self.assertIn('display_orientation.selected()', telemetry)
            self.assertIn('display_orientation.active()', telemetry)
            self.assertIn('display_orientation.pending()', telemetry)

    def test_pixels_touch_and_direct_mode_change_together(self):
        for name in DISPLAYS:
            source = (ROOT/'Module'/name/(name+'.ino')).read_text()
            if '800x480' in name:
                self.assertIn('display_orientation.active() == 0', function(source, 'render_direct'))
                self.assertIn('display_orientation.active() == 180 ? 2 : 0', function(source, 'render_rotation'))
                self.assertIn('load_display_rotation(uint8_t(', source)
                self.assertIn('if (render_rotation() == 0)', function(source, 'lvgl_flush_cb'))
            else:
                flush = function(source, 'lvgl_flush_cb')
                self.assertIn('size_t(width) * height > lvgl_buf_pixels', flush)
                self.assertIn('OfeDisplayOrientation::reverse(', flush)
                self.assertIn('gfx->width() - area->x2 - 1', flush)
                touch = function(source, 'lvgl_touch_cb')
                self.assertIn('x = gfx->width() - 1 - x', touch)
                self.assertIn('y = gfx->height() - 1 - y', touch)
                self.assertIn('load_display_rotation(0)', source)

    def test_mcu_capability_validation_and_echo(self):
        for name in MCUS:
            src = ROOT/'OpenFumeExtractorMaster'/name/'src'
            scheduler = (src/'MasterScheduler.cpp').read_text()
            method = block(scheduler, r'^bool MasterScheduler::setDisplaySettings\(')
            self.assertIn('!rec->display_rotation_supported', method)
            self.assertIn('rotation_requested ? 7 : (backlight_requested ? 6 : 4)', method)
            self.assertIn('resp.len < 8 || resp.payload[7] != rotation', method)
            self.assertIn('!backlight_requested && !rotation_requested', method)
            self.assertIn('rec->display_rotation_supported = resp.len >= 30', scheduler)
            control = function((src/'WebControls.inc.h').read_text(), 'web_handle_display_set')
            self.assertIn('value != "0" && value != "180"', control)
            queue = (src/'MasterCommandQueue.inc.h').read_text()
            self.assertIn('(uint8_t)r.w1, (uint8_t)r.w2)', queue)
            self.assertIn('r.w2 = rotation;', queue)

    def test_mqtt_and_web_controls(self):
        for name in MCUS:
            src = ROOT/'OpenFumeExtractorMaster'/name/'src'
            mqtt = (src/'MasterMqtt.inc.h').read_text()
            self.assertEqual(mqtt.count('"locate", "connection_warnings", "rotation"'), 2)
            self.assertIn('mqtt_module_command_leaf(addr, "display_rotation")', mqtt)
            self.assertIn('action == "display_rotation"', mqtt)
            discovery = mqtt.split('if (m.display_rotation_supported)', 1)[1].split('if (m.display_backlight_supported)', 1)[0]
            strings = [ast.literal_eval(token) for token in __import__('re').findall(r'"(?:\\.|[^"\\])*"', discovery)]
            options = [json.loads('{' + text[1:] + '}')['options'] for text in strings
                       if text.startswith(',"options":') and '0\\u00b0' in text]
            self.assertIn(['0\N{DEGREE SIGN}', '180\N{DEGREE SIGN}'], options)
            web = (src/'WebStatus.inc.h').read_text()
            self.assertIn('displayRotationSet(${m.addr})', web)
            self.assertIn('rs.hidden=!m.display_rotation_supported', web)
            self.assertIn('!!m.display_rotation_pending', web)

    def test_actual_web_rotation_command(self):
        node = shutil.which('node')
        if not node:
            self.skipTest('Node.js unavailable')
        source = (ROOT/'OpenFumeExtractorMaster'/MCUS[0]/'src/WebStatus.inc.h').read_text()
        command = next(line for line in source.splitlines() if line.startswith('async function displayRotationSet(addr)'))
        script = '''const assert=require('node:assert/strict');let el={value:'180',disabled:false},calls=[],alerts=[],dirty=0;
const document={getElementById:()=>el};const displayHoldUntil={};
const clearFieldDirty=()=>dirty++;const alert=t=>alerts.push(t);
let ok=true,fail=false;const fetch=async(url,args)=>{calls.push([url,args]);if(fail)throw Error('network');return {ok,text:async()=> 'rejected'}};
''' + command + '''
(async()=>{await displayRotationSet(65);assert.equal(calls[0][0],'/display/set?addr=65&rotation=180');
assert.equal(calls[0][1].method,'POST');assert.equal(dirty,1);assert.equal(el.disabled,false);
el.value='90';await displayRotationSet(65);assert.equal(calls.length,1);
el.value='0';ok=false;await displayRotationSet(65);assert.deepEqual(alerts,['rejected']);assert.equal(displayHoldUntil[65],undefined);
ok=true;fail=true;await displayRotationSet(65);assert.equal(alerts[1],'network');assert.equal(el.disabled,false);
})().catch(e=>{console.error(e);process.exit(1)});
'''
        subprocess.run([node, '-e', script], check=True, timeout=30)


if __name__ == '__main__':
    unittest.main()
