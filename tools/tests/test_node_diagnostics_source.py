from pathlib import Path
import re
import struct
import unittest

ROOT=Path(__file__).resolve().parents[2]
MODULES=[p for p in (ROOT/'Module').iterdir() if (p/(p.name+'.ino')).is_file()]
MCUS=[ROOT/'OpenFumeExtractorMaster'/p for p in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE')]


class NodeDiagnosticsTests(unittest.TestCase):
    def test_all_nodes_boot_once_and_share_helpers(self):
        baseline=ROOT/'Module/FanIoModule/src'
        for folder in MODULES+MCUS:
            for name in ('NodeDiagnostics.h','NodeFaults.h'):
                self.assertEqual((baseline/name).read_bytes(),(folder/'src'/name).read_bytes(),str(folder))
            ino=(folder/(folder.name+'.ino')).read_text(encoding='utf-8-sig')
            self.assertIn('static OfeNodeDiagnostics node_diagnostics;',ino)
            if folder in MODULES:
                self.assertIn('void setup() {\n  node_diagnostics.begin(',ino)
            else:
                self.assertEqual((folder/'src/MasterSetup.inc.h').read_text().count('node_diagnostics.begin('),1)
        helper=(baseline/'NodeDiagnostics.h').read_text()
        self.assertNotIn('esp_core_dump_image_erase(',helper)
        self.assertNotIn('esp_partition_write(',helper)
        self.assertNotIn('esp_partition_erase_range(',helper)
        self.assertEqual(helper.count('esp_core_dump_image_check()'),1)

    def test_every_executor_exposes_queries_and_full_help(self):
        for folder in MODULES:
            if folder.name.startswith('Display'):
                ino=(folder/(folder.name+'.ino')).read_text(encoding='utf-8-sig')
                self.assertIn('if (display_node_cli_diagnostics(command)) return;',ino)
                self.assertIn('else if (!strcmp(command, "faults")) serial_cli_print_faults();',ino)
                self.assertIn('ui_diagnostic || !strcmp(command, "faults")',ino)
                for command in ('resetinfo','crash','faults'):
                    self.assertIn('Entry, "'+command+'"',ino)
            else:
                file='FanIoCli.inc.h' if folder.name=='FanIoModule' else 'OfeNodeCliModule.inc.h'
                executor=(folder/'src'/file).read_text()
                self.assertIn('node_diagnostics.command(command, output, capacity)',executor)
                self.assertIn('"faults"',executor)

    def test_mcu_download_auth_version_gate_and_identical_ui(self):
        ui=(MCUS[0]/'src/NodeCliWebUi.h').read_bytes()
        for folder in MCUS:
            self.assertEqual(ui,(folder/'src/NodeCliWebUi.h').read_bytes())
            queries=(folder/'src/MasterCliQueries.inc.h').read_text()
            self.assertIn('ofe_node_diag::handles(command)',queries)
            self.assertIn('case MasterCliQuery::Faults:',queries)
            self.assertIn('scheduler.firmwareUpdateActive()',queries)
            server=(folder/'src/WebServer.inc.h').read_text()
            route=next(line for line in server.splitlines() if 'web.on("/cli/page"' in line)
            self.assertIn('web_require_auth()',route)
            self.assertIn('diagnosticsSupported(', (folder/'src/WebNodeCli.inc.h').read_text())

    def test_existing_export_tables_reserve_core_dump_without_layout_change(self):
        checked=0
        for folder in MODULES:
            for table in folder.glob('build/*/*.partitions.bin'):
                core=[]
                data=table.read_bytes()
                for offset in range(0,len(data)-31,32):
                    magic,kind,subtype,start,size,label,flags=struct.unpack_from('<HBBII16sI',data,offset)
                    if magic!=0x50AA:continue
                    if kind==1 and subtype==3:core.append((start,size))
                self.assertEqual(len(core),1,str(table))
                self.assertGreaterEqual(core[0][1],65536,str(table))
                checked+=1
        if not checked:self.skipTest('No exported partition tables are present')


if __name__=='__main__':unittest.main()
