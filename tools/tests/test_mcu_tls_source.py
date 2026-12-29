"""Source boundaries supplement real Mbed TLS, relay and aiohttp TLS tests."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT/'OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src'


class TlsSourceTests(unittest.TestCase):
    def test_browser_polling_coordination_is_https_only(self):
        shell = (SRC/'WebShell.inc.h').read_text()
        self.assertIn('js += F(OFE_WEB_HTTPS_POLLING_SCRIPT);\n#endif', shell)
        self.assertIn('window.OFE_TLS_POLL_LANES=2', shell)
        source = (SRC/'WebHttpsPolling.h').read_text()
        self.assertIn("if(location.protocol!=='https:')return", source)
        self.assertIn('await complete(response);return response', source)
        self.assertIn('pending>=8', source)
        self.assertNotIn('setInterval', source)

    def test_p4_tls_memory_is_configured_before_network_workers(self):
        setup = (SRC/'MasterSetup.inc.h').read_text()
        self.assertLess(setup.index('OfeWebTls::configureMemory()'), setup.index('ui_config_load()'))
        self.assertIn('#if WEB_ENABLE && OFE_WEB_HTTPS_ENABLE && defined(CONFIG_IDF_TARGET_ESP32P4)', setup)
        memory = (SRC/'WebTlsMemory.h').read_text()
        self.assertIn('count > SIZE_MAX / size', memory)
        self.assertIn('mbedtls_platform_set_calloc_free', memory)
        self.assertIn('MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT', memory)
        self.assertIn('MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT', memory)

    def test_status_summary_background_reads_share_the_gate(self):
        source = (SRC/'WebHttpsPolling.h').read_text()
        paths = source.split('const paths=new Set([', 1)[1].split(']);', 1)[0]
        for endpoint in ('/logic/list', '/logic/json', '/descriptors', '/usb/status'):
            with self.subTest(endpoint=endpoint):
                self.assertIn(repr(endpoint), paths)
        status = (SRC/'WebStatus.inc.h').read_text()
        summary = status.split('async function loadLogicSummary(', 1)[1].split('function renderRules(', 1)[0]
        self.assertIn("fetch('/logic/list'", summary)
        self.assertIn("fetch('/logic/json?slot='", summary)

    def test_https_is_opt_in_loopback_only_and_sdk_crypto(self):
        config = (SRC/'WebTlsConfig.h').read_text()
        self.assertIn('#define OFE_WEB_HTTPS_ENABLE 0', config)
        globals_ = (SRC/'MasterGlobals.inc.h').read_text()
        self.assertIn('WebServer web(IPAddress(127,0,0,1), OFE_WEB_INTERNAL_PORT)', globals_)
        source = (SRC/'OfeWebTls.cpp').read_text()
        self.assertIn('httpd_ssl_start', source)
        self.assertIn('config.session_tickets = sdkServerTicketsAvailable()', source)
        self.assertIn('CONFIG_ESP_TLS_SERVER_SESSION_TICKETS', source)
        self.assertIn('startSdkHttps(&server, &config)', source)
        self.assertIn('config.httpd.lru_purge_enable = true', source)
        self.assertIn('config.httpd.keep_alive_idle = 15', source)
        self.assertNotIn('vTaskDelay(pdMS_TO_TICKS(1))', source)
        self.assertIn('mbedtls_x509write_crt_set_subject_alternative_name', source)
        self.assertIn('mbedtls_pk_check_pair', source)
        self.assertIn('identity_->uid == uid_', source)
        self.assertIn('no HTTP fallback', source)
        self.assertIn('HandshakeMs = 4000', source)
        self.assertIn('heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)', source)
        self.assertIn('!proxy_ready || internal_free < 65536', source)
        proxy = (SRC/'WebTlsProxy.h').read_text()
        self.assertIn('esp_http_client_delete_header(client_, name)', proxy)
        self.assertIn('config.max_authorization_retries = -1', proxy)
        self.assertIn('config.disable_auto_redirect = true', proxy)
        self.assertIn('esp_http_client_is_complete_data_received', proxy)

    def test_mqtt_tls_does_not_silently_disable_verification(self):
        mqtt = (SRC/'MasterMqtt.inc.h').read_text()
        self.assertNotIn('setInsecure', mqtt)
        self.assertIn('if (!mqtt_configure_client())', mqtt)
        self.assertIn('mqtt_tls_client.setCACert(client_ca.c_str())', mqtt)
        self.assertIn('mqtt_copy_ca(client_ca)', mqtt)
        cli = (SRC/'MasterCliQueries.inc.h').read_text()
        self.assertNotIn('F("insecure")', cli)
        self.assertIn('blocked: CA required', cli)
        config = (SRC/'WebConfig.inc.h').read_text()
        self.assertEqual(config.count('ofe_mqtt_tls::validConfig('), 3)
        self.assertNotIn('compatibility mode without certificate verification', config)
        self.assertIn("id='mqtt_ca' name='mqtt_ca' rows='16'", config)
        self.assertIn('min-height:280px;height:320px;', config)
        self.assertIn('resize:vertical;', config)

    def test_no_key_export_and_no_http_redirect_in_tls_build(self):
        config = (SRC/'WebConfig.inc.h').read_text()
        self.assertNotIn("location.href='http://", config)
        self.assertNotIn('identity_->key', config)
        server = (SRC/'WebServer.inc.h').read_text()
        route = server.split('web.on("/config/https.crt"', 1)[1].split('web.begin()', 1)[0]
        self.assertIn('web_require_config_auth()', route)
        self.assertIn('web_tls.certificate()', route)
        self.assertNotIn('identity_->key', route)
