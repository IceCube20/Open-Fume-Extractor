from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[2]


class SetupAuthTests(unittest.TestCase):
    def test_setup_auth_is_shared_and_not_a_normal_api_session(self):
        for board in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
            src=ROOT/'OpenFumeExtractorMaster'/board/'src'
            security=(src/'WebSecurity.inc.h').read_text(encoding='utf-8-sig')
            config=(src/'WebConfig.inc.h').read_text(encoding='utf-8-sig')
            server=(src/'WebServer.inc.h').read_text(encoding='utf-8-sig')
            general=security.split('static bool web_require_auth(',1)[1].split('static bool web_require_config_auth()',1)[0]
            self.assertNotIn('web_setup_session_ok()',general)
            self.assertIn('if (!web_check_credentials()) return false;',general)
            self.assertIn('if (captive_active && web_password_change_required) return true;',security)
            self.assertIn('web_setup_session_ok() || web.authenticate(web_auth_user, web_auth_password)',security)
            self.assertIn('HttpOnly; SameSite=Strict',security)
            self.assertIn('Path=/config; Max-Age=600',security)
            self.assertIn('#if OFE_WEB_HTTPS_ENABLE\n  cookie += F("; Secure");',security)
            self.assertIn('"Cookie"',security)
            self.assertIn('web_setup_grant_epoch != web_setup_auth_epoch.load',security)
            login=config.split('static void web_handle_setup_login() {',1)[1].split('\n}',1)[0]
            self.assertIn('!web_post_origin_ok() || !web_csrf_ok()',login)
            self.assertIn('!captive_active || web_password_change_required',login)
            self.assertLess(login.index('password != String(web_auth_password)'),login.index('web_setup_session_begin();'))
            self.assertIn('web.on("/config/setup-login", HTTP_POST, web_handle_setup_login);',server)
            self.assertNotIn('web.on("/config/setup-login", HTTP_GET',server)
            save=config.split('static void web_handle_config_password() {',1)[1].split('\n}',1)[0]
            self.assertLess(save.index('if (!written)'),save.index('web_setup_session_begin();'))
            self.assertIn('web.send(303, "text/plain; charset=utf-8", "");',save)
            network=(src/'MasterNetwork.inc.h').read_text(encoding='utf-8-sig')
            self.assertGreaterEqual(network.count('web_setup_session_invalidate();'),3)


if __name__=='__main__':
    unittest.main()
