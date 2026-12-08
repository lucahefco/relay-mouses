import sys
import time
import unittest
from types import SimpleNamespace
from unittest.mock import patch
from app.services.relay_transport import RelayTransport
from app.core.physical_input_protocol import PhysicalInput, SESSION_START, RELEASE, HEARTBEAT


class FakeSerial:
    def __init__(self,*args,**kwargs):
        self.incoming=bytearray(b'V105,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,RELAY1,0,0\n')
        self.writes=[];self.closed=False
    def reset_input_buffer(self):pass
    def open(self):self.closed=False
    @property
    def in_waiting(self):return len(self.incoming)
    def read(self,n):
        result=bytes(self.incoming[:n]);del self.incoming[:n];return result
    def write(self,data):self.writes.append(bytes(data));return len(data)
    def close(self):self.closed=True


def until(predicate,timeout=1):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if predicate():return
        time.sleep(.002)
    raise AssertionError('Timed out')


class TransportTests(unittest.TestCase):
    def setUp(self):
        self.fake=FakeSerial()
        self.serial_patch=patch.dict(sys.modules,{'serial':SimpleNamespace(Serial=lambda *a,**k:self.fake)})
        self.serial_patch.start()
        self.transport=RelayTransport()
    def tearDown(self):
        self.transport.close();self.serial_patch.stop()
    def connect(self):
        self.transport.connect('TEST_ONLY');until(lambda:self.transport.ready)
    def test_connection_never_arms_or_moves(self):
        self.connect();time.sleep(.03)
        self.assertFalse(self.transport.armed);self.assertEqual(self.fake.writes,[])
    def test_requires_relay_handshake(self):
        with self.assertRaises(RuntimeError):self.transport.arm()
    def test_control_lines_inactive(self):
        self.connect()
        self.assertFalse(self.fake.dtr)
        self.assertFalse(self.fake.rts)
        self.assertEqual(self.fake.port,'TEST_ONLY')
    def test_queue_metrics_are_aggregate_and_reset_on_connect(self):
        self.connect();self.transport.arm()
        self.transport.mouse(20,-10,0,0)
        until(lambda:self.transport.sent>=2)
        self.assertGreaterEqual(self.transport.max_queue_depth,1)
        self.assertGreaterEqual(self.transport.max_queue_age_ms,0)
        self.transport.close();self.transport.connect('TEST_ONLY')
        self.assertEqual(self.transport.max_queue_depth,0)
        self.assertEqual(self.transport.max_queue_age_ms,0)
    def test_stopped_transport_rejects_commands(self):
        self.connect();self.transport.close()
        self.assertFalse(self.transport.send_raw(b'command'))
    def test_raw_counts_wheel_and_buttons_preserved(self):
        self.connect();self.transport.arm()
        self.transport.mouse(1234,-4321,30,1)
        self.transport.mouse(0,0,90,0)
        until(lambda:len(self.fake.writes)>=3)
        decoded=[PhysicalInput.decode(p) for p in self.fake.writes]
        self.assertEqual(decoded[0].kind,SESSION_START)
        motion=[p for p in decoded if p.kind==1]
        self.assertEqual([(p.dx,p.dy,p.wheel,p.buttons) for p in motion],[(1234,-4321,0,1),(0,0,1,0)])
    def test_close_sends_release(self):
        self.connect();self.transport.arm();self.transport.close()
        self.assertEqual(PhysicalInput.decode(self.fake.writes[-1]).kind,RELEASE)
        self.assertTrue(self.fake.closed)
    def test_event_loop_hang_pauses(self):
        self.connect();self.transport.arm()
        self.transport.ui_heartbeat=time.monotonic()-1
        until(lambda:not self.transport.armed)
        until(lambda:any(PhysicalInput.decode(p).kind==RELEASE for p in self.fake.writes))
    def test_overload_does_not_silently_drop_then_continue(self):
        t=RelayTransport();t.connected=True;t.armed=True
        for _ in range(257):t.send_raw(b'test')
        self.assertFalse(t.armed);self.assertTrue(t._stop.is_set())
        self.assertIn('overloaded',t.error)


if __name__=='__main__':unittest.main()
