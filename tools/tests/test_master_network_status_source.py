from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2] / "OpenFumeExtractorMaster/OpenFumeExtractorMCU_S3/src"


class MasterNetworkStatusTests(unittest.TestCase):
    def source(self, name):
        return (ROOT / name).read_text(encoding="utf-8-sig")

    def test_live_and_brief_status_report_actual_interface(self):
        for name in ("WebStatus.inc.h", "WebDisplayBle.inc.h"):
            source = self.source(name)
            for helper in ("master_network_transport_key()", "master_ethernet_ready()", "master_wifi_enabled()"):
                self.assertIn(helper, source, name)
        icons = self.source("WebTransportIcons.h")
        self.assertIn("s.network_transport", icons)
        self.assertNotIn("!!s.wifi)", icons)  # Legacy field is provisioning readiness, not the radio state.
        self.assertIn('data-network-icon="ethernet"', icons)
        self.assertIn('data-network-icon="wifi"', icons)

    def test_wifi_stop_is_policy_owned_and_not_continuously_rpc_polled(self):
        source = self.source("WebServer.inc.h")
        self.assertIn("!master_lan_wifi_policy.suspended()", source)
        self.assertIn("master_lan_wifi_policy.confirmSuspended()", source)
        self.assertIn("master_display_ble.active() || master_update_active || scheduler.firmwareUpdateActive()", source)
        self.assertNotIn("hostedDeinit", source)
        self.assertNotIn("WiFi.disconnect(true, true)", source)

    def test_network_reconnect_does_not_touch_mqtt_socket_from_http(self):
        self.assertIn("mqtt_network_reconnect_requested.store(true)", self.source("WebServer.inc.h"))
        self.assertNotIn("mqtt_client.disconnect()", self.source("WebServer.inc.h"))
        self.assertIn("mqtt_network_reconnect_requested.exchange(false)", self.source("MasterMqtt.inc.h"))

    def test_mdns_is_stopped_before_wifi_netifs_are_destroyed(self):
        source = self.source("WebServer.inc.h")
        begin = source.index("static bool wifi_change_mode(wifi_mode_t mode)")
        wrapper = source[begin:source.index("\n}\n", begin)]
        self.assertLess(wrapper.index("stop_mdns_service();"), wrapper.index("WiFi.mode(mode)"))
        self.assertEqual(source.count("WiFi.mode("), 1)
        connected = source[source.index("static void wifi_on_sta_connected()") :]
        connected = connected[:connected.index("\n}\n")]
        self.assertLess(connected.index("stop_mdns_service();"), connected.index("WiFi.softAPdisconnect(true)"))
        self.assertIn("wifi_change_mode(WIFI_STA)", self.source("WebConfig.inc.h"))
        self.assertNotIn("WiFi.mode(", self.source("WebConfig.inc.h"))

    def test_mdns_start_is_idempotent_and_cleans_up_failed_begin(self):
        source = self.source("WebStatus.inc.h")
        function = source[source.index("static void start_mdns_service()") :]
        function = function[:function.index("\n}\n")]
        self.assertLess(function.index("if (mdns_service_started) return;"), function.index("MDNS.begin("))
        self.assertNotIn("MDNS.end()", function)
        self.assertIn("mdns_service_started = true;", function)
        self.assertIn("stop_mdns_service();", function)

    def test_config_redirect_prefers_actual_ethernet_ip(self):
        source=self.source("WebConfig.inc.h")
        self.assertIn("const IPAddress redirect_ip=master_ethernet_ready()",source)
        self.assertIn("master_ethernet_settings().use_static ? master_ethernet_settings().ip : master_network_ip()",source)
        self.assertIn("if (redirect_ip!=IPAddress(0,0,0,0))",source)


if __name__ == "__main__":
    unittest.main()
