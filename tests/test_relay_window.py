import os
os.environ.setdefault('QT_QPA_PLATFORM','offscreen')
import time
import unittest
from unittest.mock import patch
from PySide6.QtWidgets import QApplication
from app.relay_main import RelayWindow


class WindowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app=QApplication.instance() or QApplication([])
    def setUp(self):
        with patch('app.relay_main.candidates',return_value=[]):
            self.window=RelayWindow(capture=False)
        self.window.timer.stop()
        t=self.window.transport
        t.connected=True;t.ready=True;t.session_ack_supported=True;t.last_feedback=time.monotonic()
    def tearDown(self):
        self.window.close()
    def feedback(self,slot,ack=0,result=0):
        fields=['V105']+['0']*33
        fields[1]=str(ack);fields[2]=str(slot);fields[24]='RELAY1';fields[33]=str(result)
        self.window.transport._rx.extend((','.join(fields)+'\n').encode())
        self.window.update_status()
    def catalog(self):
        w=self.window;w.catalog_requested=True
        for slot in range(48):
            w._catalog_line(['RCAT',str(slot),str(int(slot in (2,5))),str(0 if slot==5 else 1),'54657374'])
        w._catalog_line(['RCAT','END'])
    def test_catalog_contains_only_occupied_firmware_slots(self):
        self.catalog()
        self.assertEqual([self.window.profiles.itemData(i) for i in range(2)],[5,2])
        self.assertEqual(self.window.profiles.count(),2)
    def test_confirmed_slot_sync_and_next_is_firmware_command(self):
        self.catalog();self.feedback(5)
        self.assertEqual(self.window.profiles.currentData(),5)
        self.window.next_profile()
        packet=self.window.transport._queue.get_nowait()[1]
        self.assertEqual(packet[3],8)
        self.assertEqual(self.window.profiles.currentData(),5)
    def test_rejected_command_does_not_claim_selection(self):
        self.catalog();self.feedback(5)
        self.window.profile_command(3,2)
        seq=self.window.pending_command[0]
        self.feedback(5,seq,2)
        self.assertEqual(self.window.profiles.currentData(),5)
        self.assertIsNone(self.window.pending_command)
        self.assertIn('rejected',self.window.error.text())
    def test_pending_session_not_displayed_as_forwarding(self):
        self.window.transport.starting=True
        self.window.update_status()
        self.assertIn('waiting for firmware',self.window.bridge_status.text())
        self.assertNotIn('Forwarding',self.window.bridge_status.text())
    def test_incomplete_catalog_not_committed(self):
        w=self.window;w.catalog_requested=True
        w._catalog_line(['RCAT','0','1','0','54657374'])
        w._catalog_line(['RCAT','END'])
        self.assertIsNone(w.profiles.currentData())
        self.assertIn('Incomplete',w.error.text())


if __name__=='__main__':unittest.main()

