from pathlib import Path
import re
import unittest
ROOT=Path(__file__).resolve().parents[2]
MCU=ROOT/'OpenFumeExtractorMaster'
class NodeCliTests(unittest.TestCase):
    def test_display_full_cli_is_deferred_and_bounded(self):
        baseline=ROOT/'Module/DisplayModule_P4_800x480/src'
        for folder in (ROOT/'Module').iterdir():
            if not folder.name.startswith('DisplayModule'):continue
            src=folder/'src'
            for name in ('OfeDisplayCliRemote.h','OfeDisplayCliCapture.h'):
                self.assertEqual((baseline/name).read_bytes(),(src/name).read_bytes())
            adapter=(src/'OfeDisplayNodeCli.inc.h').read_text()
            handler=adapter.split('static void display_node_cli_handle(',1)[1].split('static bool display_node_cli_local(',1)[0]
            self.assertNotIn('serial_cli_execute(',handler)
            tick=adapter.split('static void display_node_cli_tick()',1)[1]
            self.assertIn('else serial_cli_execute(command)',tick)
            self.assertIn('deliveredOrExpired',tick)
            self.assertIn('MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT',adapter)
            ino=(folder/(folder.name+'.ino')).read_text(encoding='utf-8-sig')
            self.assertIn('display_cli_capture.write(',ino)
            self.assertIn('display_node_cli_begin();',ino)
            self.assertIn('lv_timer_set_period(timer, 16)',(src/'OfeDisplayHomeActivityUi.h').read_text())
    def test_protocol_identical(self):
        header=(ROOT/'Module/FanIoModule/src/NodeCliProtocol.h').read_text()
        for board in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            self.assertEqual(header,(MCU/board/'src/NodeCliProtocol.h').read_text(),board)
        for folder in (ROOT/'Module').iterdir():
            if (folder/(folder.name+'.ino')).is_file():
                self.assertEqual(header,(folder/'src/NodeCliProtocol.h').read_text(),folder.name)
    def test_uniform_help_and_all_node_adapters(self):
        help_header=(ROOT/'Module/FanIoModule/src/NodeCliHelp.h').read_text()
        common=(ROOT/'Module/FanIoProModule/src/OfeNodeCliModule.inc.h').read_text()
        display=(ROOT/'Module/DisplayModule_P4_800x480/src/OfeDisplayNodeCli.inc.h').read_text()
        for folder in (ROOT/'Module').iterdir():
            ino=folder/(folder.name+'.ino')
            if not ino.is_file():continue
            text=ino.read_text(encoding='utf-8-sig')
            self.assertEqual(help_header,(folder/'src/NodeCliHelp.h').read_text(),folder.name)
            if folder.name.startswith('DisplayModule'):
                self.assertEqual(display,(folder/'src/OfeDisplayNodeCli.inc.h').read_text(),folder.name)
                self.assertIn('display_node_cli_tick();',text,folder.name)
                self.assertIn('node_cli_telemetry.store(',text,folder.name)
                self.assertIn('ofe_node_cli_help::Header',text,folder.name)
                help_text=text.split('static void serial_cli_print_help() {',1)[1].split('static void serial_cli_print_heap()',1)[0]
                for command in re.findall(r'ofe_node_cli_help::Entry, "([^"]+)"',help_text):
                    self.assertLessEqual(len(command),24,folder.name+': '+command)
                body=text.split('static void handle_frame(const Frame& req) {',1)[1]
                self.assertLess(body.index('display_node_cli_handle(req)'),body.index('last_master_ms = millis()'),folder.name)
                self.assertLess(text.index('display_node_cli_local(command)'),text.index('DiagnosticLock ui_lock',text.index('static void serial_cli_execute(')),folder.name)
            elif folder.name!='FanIoModule':
                self.assertEqual(common,(folder/'src/OfeNodeCliModule.inc.h').read_text(),folder.name)
                self.assertIn('node_cli_tick();',text,folder.name)
                self.assertIn('node_cli_stats = bus.stats()',text,folder.name)
                handler='handle_rs485' if folder.name in ('JbcBusModule','JbcUsbModule') else 'handle_frame'
                body=text.split('static void '+handler+'(const Frame& req) {',1)[1]
                self.assertLess(body.index('node_cli_handle(req)'),body.index('last_master_ms = millis()'),folder.name)
        execute=common.split('static void node_cli_execute(',1)[1].split('static void node_cli_handle(',1)[0]
        display_execute=display.split('static void display_node_cli_execute(',1)[1].split('static void display_node_cli_handle(',1)[0]
        for body in (execute,display_execute):
            for bad in ('Serial.','bus.send','new ','malloc(','String ','prefs.','lv_'):
                self.assertNotIn(bad,body)
        self.assertIn('DisplayStatusExchange::TransportGuard guard',display)
        self.assertIn('Serial.availableForWrite()',common)
        self.assertIn('n<64 && Serial.available()',common)
    def test_local_output_outside_state_guard_and_no_shell(self):
        text=(ROOT/'Module/FanIoModule/src/FanIoCli.inc.h').read_text()
        execute=text.split('static void fan_cli_execute(',1)[1].split('static void fan_cli_handle(',1)[0]
        for bad in ('Serial.','bus.send','new ','malloc(','String ','prefs.'):
            self.assertNotIn(bad,execute)
        self.assertIn('if (fw_update_active || output_enabled || io_output_mask)',execute)
        self.assertIn('Serial.availableForWrite()',text)
        self.assertIn('overflow || !ofe_node_cli::normalize',text)
        self.assertIn('n < 64 && Serial.available()',text)
    def test_diagnostics_do_not_refresh_failsafe(self):
        text=(ROOT/'Module/FanIoModule/FanIoModule.ino').read_text(encoding='utf-8-sig')
        handle=text.split('static void handle_frame(const Frame& req) {',1)[1]
        self.assertLess(handle.index('req.cmd == ofe_node_cli::Command'),handle.index('last_master_ms = millis()'))
        self.assertIn('fan_cli_bus_stats = bus.stats()',text)
    def test_web_security_queue_and_nav_all_boards(self):
        for board in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            src=MCU/board/'src'
            server=(src/'WebServer.inc.h').read_text()
            for path in ('/cli','/cli/nodes','/cli/page'):
                route=next(x for x in server.splitlines() if f'web.on("{path}"' in x)
                self.assertIn('web_require_auth()',route)
            self.assertIn('href=\'/cli\'',(src/'WebShell.inc.h').read_text())
            self.assertIn('href="/cli"',(src/'WebStatus.inc.h').read_text())
            self.assertIn('command.length()!=strlen(command.c_str())',(src/'WebNodeCli.inc.h').read_text())
            queue=(src/'MasterCommandQueue.inc.h').read_text()
            self.assertIn('master_command_submit(r)',queue)
            self.assertIn('MASTER_CMD_NODE_CLI_PAGE',queue)
            sched=(src/'MasterScheduler.cpp').read_text()
            body=sched.split('bool MasterScheduler::nodeCliPage(',1)[1].split('bool MasterScheduler::moduleReboot(',1)[0]
            self.assertEqual(body.count('request(addr,'),1)
            self.assertIn('firmwareUpdateActive() || scanJobActive()',body)
            self.assertIn('ofe_node_cli::supported(node->type',body)
            self.assertIn('MODULE_DISPLAY ? 120U : 40U',body)
            self.assertIn('< 25U',body)
    def test_queries_share_formatters_instead_of_redirecting_serial(self):
        src=MCU/'OpenFumeExtractorMCU_S3/src'
        queries=(src/'MasterCliQueries.inc.h').read_text()
        self.assertNotIn('Serial.',queries)
        self.assertIn('master_cli_print_modules(out)',queries)
        self.assertIn('master_cli_print_network(out)',queries)
        self.assertIn('master_cli_print_mqtt(out)',queries)
        node=(src/'MasterNodeCli.inc.h').read_text()
        serial=(src/'MasterCli.inc.h').read_text()
        self.assertIn('master_cli_query(command, out)',node)
        self.assertIn('serial_cli_fetch(0, lower.c_str())',serial)
        self.assertIn('BasicSession<MCU_CLI_OUTPUT_CAPACITY, true>',node)
if __name__=='__main__':unittest.main()
