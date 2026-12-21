"""Keep the corrected German UI captions and fault texts on all MCU/display variants."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
BOARDS = ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE')


def visible_source(path):
    source = path.read_text(encoding='utf-8-sig')
    return re.sub(r'\\u([0-9a-fA-F]{4})', lambda m: chr(int(m[1], 16)), source)


class GermanUmlautsTests(unittest.TestCase):
    def test_corrected_web_text_is_shared_by_all_three_mcus(self):
        expected = {
            'WebStatus.inc.h': ('Spannungsstörung', 'Kanalhelligkeit ist ungültig',
                'Ungültige Fan/IO-Hardwaredatei', 'Die Datei enthält keine LED-Konfiguration für',
                'Importiert. Prüfen', 'übernehmen.', 'Adressvergabe läuft',
                'Modulfirmware unterstützt', 'zu großes Profil', 'Hardwaredatei ist zu groß'),
            'WebLogicResponsive.h': ('Baustein wählen', 'Quelle für', 'Verbindung löschen',
                'Vergrößern', 'Originalgröße', 'Quelle hinzufügen'),
            'WebUsbStorageUi.h': ('Datei ist für diesen Import zu groß',),
            'WebControls.inc.h': ('Funktion nicht unterstützt', 'Antwort noch nicht bestätigt'),
            'WebDiagnostics.inc.h': ('Unerwartete Bestätigung', "u('Länge','Length')"),
        }
        for filename, captions in expected.items():
            sources = [visible_source(ROOT/'OpenFumeExtractorMaster'/board/'src'/filename) for board in BOARDS]
            self.assertEqual(sources[0], sources[1], filename)
            self.assertEqual(sources[0], sources[2], filename)
            for caption in captions:
                self.assertIn(caption, sources[0], filename)

    def test_all_four_display_fault_labels_use_real_umlauts(self):
        displays = list((ROOT/'Module').glob('DisplayModule*/*.ino'))
        self.assertEqual(len(displays), 4)
        for ino in displays:
            source = visible_source(ino)
            self.assertIn('"Gehäufte Prüfsummenfehler"', source, ino.stem)
            self.assertNotIn('Gehaeufte Pruefsummenfehler', source, ino.stem)


if __name__ == '__main__':
    unittest.main()
