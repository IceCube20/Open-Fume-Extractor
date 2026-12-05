"""Exercise production HTTPS flow methods without a running HA installation."""
import ast
from pathlib import Path
import re
import types
import unittest
from unittest.mock import AsyncMock, Mock

from test_https import api


class FlowStub:
    def __init_subclass__(cls, **kwargs):
        pass

    def async_show_form(self, **kwargs):
        return kwargs

    def async_create_entry(self, **kwargs):
        return kwargs

    def async_abort(self, **kwargs):
        return kwargs

    def async_update_reload_and_abort(self, entry, **kwargs):
        return kwargs

    async def async_set_unique_id(self, uid):
        self.uid = uid

    def _abort_if_unique_id_configured(self):
        pass


def make_flow():
    client = types.SimpleNamespace(connect=AsyncMock(return_value={'master_uid': '0123456789ABCDEF'}))
    factory = Mock(return_value=client)
    source = Path(__file__).resolve().parents[1]/'custom_components/open_fume_extractor/config_flow.py'
    node = next(node for node in ast.parse(source.read_text()).body if getattr(node, 'name', None) == 'OfeConfigFlow')
    namespace = {
        'config_entries': types.SimpleNamespace(ConfigFlow=FlowStub), 'DOMAIN': 'open_fume_extractor',
        'callback': lambda value: value, 'normalize_host': api.normalize_host,
        'normalize_tls_fingerprint': api.normalize_tls_fingerprint, 'OfeApi': factory,
        'async_get_clientsession': lambda hass: 'session', 'login_schema': lambda defaults: dict(defaults),
        'InvalidAuth': api.InvalidAuth, 'UnsupportedFirmware': api.UnsupportedFirmware,
        'ApiError': api.ApiError, 're': re,
    }
    exec(compile(ast.Module(body=[node], type_ignores=[]), str(source), 'exec'), namespace)
    flow = namespace['OfeConfigFlow']()
    flow.hass = object()
    flow.context = {}
    return flow, factory


class HttpsFlowTests(unittest.IsolatedAsyncioTestCase):
    async def test_new_entry_normalizes_and_persists_pin(self):
        flow, factory = make_flow()
        result = await flow.async_step_user({'host': 'https://192.168.1.12', 'username': 'admin',
                                            'password': 'test', 'tls_fingerprint': 'AA:'*31+'AA'})
        self.assertEqual(result['data']['tls_fingerprint'], 'aa'*32)
        self.assertEqual(flow.uid, '0123456789ABCDEF')
        self.assertEqual(factory.call_args.args[-1], 'aa'*32)

    async def test_pin_requires_https_before_creating_client(self):
        for host, pin in (('192.168.1.12', 'aa'*32), ('https://192.168.1.12', 'broken')):
            flow, factory = make_flow()
            result = await flow.async_step_user({'host': host, 'username': 'admin',
                                                'password': 'test', 'tls_fingerprint': pin})
            self.assertEqual(result['errors'], {'tls_fingerprint': 'invalid_fingerprint'})
            self.assertNotIn('password', result['data_schema'])
            factory.assert_not_called()

    async def test_reauth_and_reconfigure_retain_pin_and_device_identity(self):
        data = {'host': 'https://192.168.1.12', 'username': 'admin', 'password': 'old', 'tls_fingerprint': 'aa'*32}
        entry = types.SimpleNamespace(data=data, unique_id='0123456789ABCDEF')
        for action in ('reauth', 'reconfigure'):
            flow, _ = make_flow()
            setattr(flow, '_get_'+action+'_entry', lambda: entry)
            result = await getattr(flow, 'async_step_'+action)(data if action == 'reauth' else None)
            self.assertEqual(result['data_schema']['tls_fingerprint'], 'aa'*32)
            self.assertNotIn('password', result['data_schema'])
            result = await flow.async_step_user({**data, 'password': 'new'})
            self.assertEqual(result['data_updates']['tls_fingerprint'], 'aa'*32)
            self.assertEqual(result['data_updates']['password'], 'new')
            self.assertEqual(result['reason'], action+'_successful')

    async def test_explicit_http_reconfigure_clears_stored_pin(self):
        for pin in ('aa'*32, 'broken', ''):
            with self.subTest(pin=pin):
                flow, factory = make_flow()
                entry = types.SimpleNamespace(data={
                    'host': 'https://192.168.1.12', 'username': 'admin',
                    'tls_fingerprint': 'aa'*32,
                }, unique_id='0123456789ABCDEF')
                flow._get_reconfigure_entry = lambda: entry
                await flow.async_step_reconfigure()
                result = await flow.async_step_reconfigure({
                    'host': '  HTTP://192.168.1.12  ', 'username': 'admin',
                    'password': 'test', 'tls_fingerprint': pin,
                })
                self.assertEqual(result['data_updates']['host'], 'http://192.168.1.12')
                self.assertEqual(result['data_updates']['tls_fingerprint'], '')
                self.assertEqual(result['reason'], 'reconfigure_successful')
                self.assertEqual(factory.call_args.args[1], 'http://192.168.1.12')
                self.assertEqual(factory.call_args.args[-1], '')

    async def test_explicit_http_without_fingerprint_is_supported(self):
        flow, factory = make_flow()
        result = await flow.async_step_user({
            'host': 'http://192.168.1.12', 'username': 'admin', 'password': 'test',
        })
        self.assertEqual(result['data']['tls_fingerprint'], '')
        self.assertEqual(factory.call_args.args[-1], '')

    async def test_http_switch_still_checks_device_identity(self):
        flow, _ = make_flow()
        flow.reconfigure_entry = types.SimpleNamespace(unique_id='FEDCBA9876543210')
        result = await flow.async_step_user({
            'host': 'http://192.168.1.12', 'username': 'admin',
            'password': 'test', 'tls_fingerprint': 'aa'*32,
        })
        self.assertEqual(result, {'reason': 'wrong_master'})

    async def test_https_failure_does_not_fall_back_to_http(self):
        flow, factory = make_flow()
        factory.return_value.connect.side_effect = api.ApiError('unavailable')
        result = await flow.async_step_user({
            'host': 'https://192.168.1.12', 'username': 'admin',
            'password': 'test', 'tls_fingerprint': 'aa'*32,
        })
        self.assertEqual(result['errors'], {'base': 'cannot_connect'})
        factory.assert_called_once()
        self.assertEqual(factory.call_args.args[1], 'https://192.168.1.12')
        self.assertEqual(result['data_schema']['tls_fingerprint'], 'aa'*32)

    async def test_https_discovery_preserves_scheme_and_requests_trust(self):
        flow, factory = make_flow()
        result = await flow.async_step_zeroconf(types.SimpleNamespace(
            host='192.168.1.12', port=443, type='_https._tcp.local.',
            properties={'ofe_uid': '0123456789abcdef'}))
        self.assertEqual(result['data_schema']['host'], 'https://192.168.1.12:443')
        self.assertEqual(flow.uid, '0123456789ABCDEF')
        self.assertNotIn('tls_fingerprint', flow.defaults)
        factory.assert_not_called()
