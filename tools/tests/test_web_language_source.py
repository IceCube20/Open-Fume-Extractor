"""Language persistence, cache identity and shared MCU UI regression checks."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / 'OpenFumeExtractorMaster'
BOARDS = ('OpenFumeExtractorMCU_S3', 'OpenFumeExtractorMCU_P4', 'OpenFumeExtractorMCU_P4_POE')


class WebLanguageTests(unittest.TestCase):
    def test_persistence_failure_does_not_change_live_language(self):
        for board in BOARDS:
            code = (ROOT / board / 'src/WebControls.inc.h').read_text(encoding='utf-8-sig')
            handler = code.split('static void web_handle_language_set() {', 1)[1].split('\n}', 1)[0]
            self.assertIn('if (lang != "en" && lang != "de")', handler)
            self.assertIn('if (!master_prefs.begin(', handler)
            self.assertIn('== lang.length()', handler)
            self.assertLess(handler.index('if (!saved)'), handler.index('lang.toCharArray(web_lang'))

    def test_status_starts_with_server_language_and_varies_its_cache_key(self):
        for board in BOARDS:
            src = ROOT / board / 'src'
            status = (src / 'WebStatus.inc.h').read_text(encoding='utf-8-sig')
            self.assertIn('web_csrf_token, web_lang);', status)
            self.assertIn("let uiLang=document.documentElement.lang==='en'?'en':'de';", status)
            self.assertIn('stateLanguageRevision===languageRevision', status)
            self.assertIn('document.documentElement.lang=', (src / 'WebShell.inc.h').read_text(encoding='utf-8-sig'))

    def test_changed_shared_sources_are_identical_on_all_boards(self):
        for filename in ('WebStatus.inc.h', 'WebShell.inc.h', 'WebControls.inc.h', 'WebTheme.h', 'WebUsbStorageUi.h'):
            sources = [(ROOT / b / 'src' / filename).read_text(encoding='utf-8-sig') for b in BOARDS]
            self.assertEqual(sources[0], sources[1], filename)
            self.assertEqual(sources[0], sources[2], filename)


if __name__ == '__main__':
    unittest.main()
