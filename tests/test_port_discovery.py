import unittest
from types import SimpleNamespace as Port
from app.services.port_discovery import select_candidate, candidates


def cp(port, serial='A'):
    return Port(device=port, serial_number=serial, description='CP2102', vid=0x10C4, pid=0xEA60)


class DiscoveryTests(unittest.TestCase):
    def test_detects_changed_port(self):
        self.assertEqual(select_candidate([cp('COM9')]).port, 'COM9')

    def test_does_not_open_unrelated_com5(self):
        other=Port(device='COM5',vid=0x1234,pid=0x5678)
        self.assertIsNone(select_candidate([other]))

    def test_multiple_adapters_require_selection(self):
        with self.assertRaises(RuntimeError): select_candidate([cp('COM5'),cp('COM9','B')])

    def test_remembers_identity_after_port_change(self):
        self.assertEqual(select_candidate([cp('COM5','B'),cp('COM12','A')],remembered_serial='A').port,'COM12')

    def test_default_preference_for_display(self):
        self.assertEqual(candidates([cp('COM9'),cp('COM5','B')])[0].port,'COM5')

    def test_disconnected_adapter(self):
        self.assertIsNone(select_candidate([]))


if __name__ == '__main__': unittest.main()
