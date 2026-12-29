import unittest
from cloud import gateway_page, vendor_origin

class CloudTest(unittest.TestCase):
    def test_local_pages(self):
        for path in ('//elsewhere','https://example.org','/\\evil','/a\n',''):
            with self.assertRaises(ValueError):
                gateway_page(2345,path)
        self.assertEqual(gateway_page(2345,'/#/home'),'http://127.0.0.1:2345/#/home')
    def test_active_config(self):
        import json, tempfile
        from pathlib import Path
        import cloud
        self.assertTrue(hasattr(cloud, 'snap_enabled'))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d)/'当前配置.conf'
            for private, brand, expected in [(False,'orca;snapmaker',True), (True,'snapmaker',False), (False,'orca',False)]:
                path.write_text(json.dumps({'app':{'stealth_mode':private,'cloud_providers':brand},'firstguide':{'finish':True}}))
                self.assertEqual(cloud.snap_enabled(path),expected)

    def test_provider_status_contract(self):
        # Native panes must be able to notify the homepage and device workspace.
        import pathlib
        root = pathlib.Path(__file__).parents[1]
        cpp = (root/'src/slic3r/GUI/WebViewDialog.cpp').read_text(encoding='utf8')
        flash = (root/'src/slic3r/Cloud/Providers/Flashforge/UI/FlashPane.hpp').read_text(encoding='utf8')
        snap = (root/'src/slic3r/Cloud/Providers/Snapmaker/UI/SnapPane.hpp').read_text(encoding='utf8')
        self.assertIn('SetFlashforgeLoginInfo', cpp)
        self.assertIn('SetSnapmakerLoginInfo', cpp)
        self.assertIn('auth_changed', flash)
        self.assertIn('session_changed', snap)
        self.assertIn('multicloud_provider_devices', cpp)
        self.assertIn('MultiCloudDevicePanel', (root/'src/slic3r/GUI/Monitor.hpp').read_text(encoding='utf8'))
        self.assertIn('MultiCloud', (root/'src/slic3r/GUI/Monitor.cpp').read_text(encoding='utf8'))

    def test_multicloud_agents(self):
        """Vendor cloud agents must be registered and wired to the right provider."""
        import pathlib
        root = pathlib.Path(__file__).parents[1]
        utils = root / 'src/slic3r/Utils'
        gui = (root / 'src/slic3r/GUI/GUI_App.cpp').read_text(encoding='utf8')
        factory = (utils / 'NetworkAgentFactory.cpp').read_text(encoding='utf8')
        factory_h = (utils / 'NetworkAgentFactory.hpp').read_text(encoding='utf8')
        providers = (utils / 'CloudProvider.hpp').read_text(encoding='utf8')

        for provider in ('flashforge', 'snapmaker'):
            self.assertIn(f'"{provider}"', providers)
        self.assertIn('FlashforgeCloudServiceAgent', factory_h)
        self.assertIn('SnapmakerCloudServiceAgent', factory_h)
        self.assertIn('FlashforgeCloudPrinterAgent::get_agent_info_static', factory)
        self.assertIn('SnapmakerCloudPrinterAgent::get_agent_info_static', factory)
        # The cloud printer agent must not reuse the upstream LAN "snapmaker" id.
        self.assertIn('"snapmaker_cloud"', (utils / 'SnapmakerCloudPrinterAgent.cpp').read_text(encoding='utf8'))
        # Provider mapping must not collapse every non-BBL agent onto orca.
        self.assertIn('FLASHFORGE_CLOUD_PROVIDER', gui)
        self.assertIn('SNAPMAKER_CLOUD_PROVIDER', gui)

    def test_snapmaker_agent_contract(self):
        """The Snapmaker agent reads the gateway snapshot, not invented endpoints."""
        import pathlib
        root = pathlib.Path(__file__).parents[1]
        src = (root / 'src/slic3r/Utils/SnapmakerCloudServiceAgent.cpp').read_text(encoding='utf8')
        self.assertIn('/api/cache/all', src)
        self.assertIn('/api/health', src)
        self.assertIn('studio_snapmaker_userlogin', src)
        self.assertIn('"devices"', src)
        # Only the documented websocket RPC method may appear.
        self.assertNotIn('action.device.', src.replace('action.device.watch', ''))

    def test_reject_foreign_origin(self):
        for u in ['https://example.org','http://flashforge.com','https://flashforge.com.other','https://user@flashforge.com']:
            self.assertIsNone(vendor_origin(u))