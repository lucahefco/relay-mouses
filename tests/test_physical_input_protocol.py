import unittest
from app.core.physical_input_protocol import PhysicalInput, PACKET_SIZE, HEARTBEAT, RELEASE, SESSION_START, crc16


class PhysicalProtocolTests(unittest.TestCase):
    def test_integer_movement_is_not_normalized_or_clamped(self):
        for x,y in [(0,0),(-32768,32767),(2**31-1,-2**31),(-123456,765432)]:
            record=PhysicalInput(0xFFFFFFFF,x,y,-120,31)
            self.assertEqual(PhysicalInput.decode(record.encode()),record)
            self.assertEqual(len(record.encode()),PACKET_SIZE)

    def test_every_single_bit_corruption_is_rejected(self):
        packet=PhysicalInput(42,300,-200,1,5).encode()
        for bit in range(len(packet)*8):
            corrupt=bytearray(packet); corrupt[bit//8]^=1<<(bit%8)
            with self.assertRaises(ValueError): PhysicalInput.decode(bytes(corrupt))

    def test_crc_reference(self):
        self.assertEqual(crc16(b'123456789'),0x29B1)

    def test_control_records_cannot_move_mouse(self):
        for kind in [HEARTBEAT,RELEASE,SESSION_START]:
            with self.assertRaises(ValueError): PhysicalInput(1,dx=1,kind=kind).encode()
            record=PhysicalInput(1,kind=kind)
            self.assertEqual(PhysicalInput.decode(record.encode()),record)

    def test_release_cannot_hold_button(self):
        with self.assertRaises(ValueError): PhysicalInput(1,buttons=1,kind=RELEASE).encode()

    def test_truncated_packet_rejected(self):
        packet=PhysicalInput(1).encode()
        for size in range(len(packet)):
            with self.assertRaises(ValueError): PhysicalInput.decode(packet[:size])


if __name__ == '__main__': unittest.main()
