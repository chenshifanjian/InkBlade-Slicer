import os, tempfile, unittest, json, time
from pathlib import Path
from unittest.mock import patch
with tempfile.TemporaryDirectory() as home, patch.dict(os.environ, HOME=home):
    import flash_control as f
from ffcloud import cloud

class Session(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.file = Path(root.name)/'session.json'
        self.enterContext(patch.object(f,'SESSION',self.file))
        self.enterContext(patch.dict(os.environ,XDG_RUNTIME_DIR=root.name))
        self.enterContext(patch.object(f,'CONF',Path(root.name)/'unused',create=True))
        self.http = self.enterContext(patch.object(cloud,'_http',return_value=(200,{'data':[]})))
        self.enterContext(patch.object(cloud,'CONF',Path(root.name)/'unused'))
        self.enterContext(patch.object(cloud,'CACHE',str(Path(root.name)/'ffcloud-access.json')))
        self.save('first')

    def save(self,value,ttl=900):
        self.file.write_text(json.dumps(dict(uid='test',access_token=value,refresh_token='dummy',expires_at=time.time()+ttl)))

    def test_polls_do_not_refresh(self):
        for _ in range(3): f._cloud().devices()
        self.assertEqual([c.args[0].startswith(cloud.API) for c in self.http.call_args_list],[True]*3)

    def test_expiry_and_recovery(self):
        self.save('expired',-1)
        with self.assertRaises(f.CloudError): f._cloud().devices()
        self.http.assert_not_called()
        self.save('renewed')
        self.assertEqual(f._cloud().access_token(),'renewed')

    def test_logout(self):
        client=f._cloud()
        self.file.unlink()
        with self.assertRaises(f.CloudError): client.devices()
        self.http.assert_not_called()

    def test_denial_never_rotates(self):
        self.http.return_value=(401,{})
        with self.assertRaises(f.CloudError): f._cloud().devices()
        self.assertEqual(self.http.call_count,1)
        self.assertTrue(self.http.call_args.args[0].startswith(cloud.API))
