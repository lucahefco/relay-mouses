import unittest
from app.services.raw_mouse import decode_buttons


class RawMouseDecodeTests(unittest.TestCase):
    def test_button_order_and_release(self):
        for index, pair in enumerate(((1,2),(4,8),(16,32),(64,128),(256,512))):
            held,_=decode_buttons(0,pair[0],0)
            self.assertEqual(held,1<<index)
            self.assertEqual(decode_buttons(held,pair[1],0)[0],0)

    def test_motion_does_not_release_held_buttons(self):
        self.assertEqual(decode_buttons(31,0,0),(31,0))

    def test_signed_and_partial_wheel_preserved(self):
        self.assertEqual(decode_buttons(0,0x400,0xFF88),(0,-120))
        self.assertEqual(decode_buttons(0,0x400,30),(0,30))

    def test_horizontal_scroll_not_misread_as_vertical(self):
        self.assertEqual(decode_buttons(0,0x800,120),(0,0))


if __name__ == '__main__': unittest.main()
