import unittest
from unittest.mock import Mock, patch
import tempfile, os
with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, HOME=tmp):
    import flash_control as f

class Target(unittest.TestCase):
    def setUp(self):
        self.cloud = Mock()
        self.rows = [dict(deviceID=i, deviceName='AD5X', lastMqttStatus='online', gTopic=str(i)) for i in (11,22)]
        self.cloud.devices.return_value = self.rows
        self.cloud.detail.return_value = dict(jobID='new',status='printing')

    def test_second_same_name(self):
        dev, _ = f._device(self.cloud,'22')
        self.assertEqual(dev['deviceID'],22)
        self.cloud.detail.assert_called_once_with(22)

    def test_no_guess(self):
        for key in ('',None,'missing'):
            with self.assertRaises(f.CloudError): f._device(self.cloud,key)
        self.rows.append(self.rows[0])
        with self.assertRaises(f.CloudError): f._device(self.cloud,'11')

    def test_recheck(self):
        with patch.object(f,'_cloud',return_value=self.cloud), patch.object(f.N,'NetLib') as net:
            with self.assertRaises(f.CloudError): f.command('cancel','22','old')
            self.rows[1]['lastMqttStatus']=None
            with self.assertRaises(f.CloudError): f.command('pause','22','new')
            net.assert_not_called()
