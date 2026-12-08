import unittest
import ctypes
from app.services.raw_mouse import decode_buttons, RawMouseReader, Header, Mouse


class RawMouseDecodeTests(unittest.TestCase):
    def test_reused_buffer_preserves_thousand_reports(self):
        reader=RawMouseReader(); reports=[]
        reader.signals.report.connect(reports.append)
        size=ctypes.sizeof(Header)+ctypes.sizeof(Mouse)
        buffer=ctypes.create_string_buffer(size)
        header=Header.from_buffer(buffer);header.kind=0;header.device=123;header.size=size
        mouse=Mouse.from_buffer(buffer,ctypes.sizeof(Header));mouse.x=17;mouse.y=-9
        class Fake:
            def GetRawInputData(self,handle,kind,dest,length,header_size):
                ctypes.cast(length,ctypes.POINTER(ctypes.c_uint)).contents.value=size
                if dest is not None:ctypes.memmove(dest,buffer,size)
                return size if dest is not None else 0
        reader._user32=Fake();original=reader._buffer
        for _ in range(1000):reader._read(1)
        self.assertIs(reader._buffer,original)
        self.assertEqual(len(reports),1000)
        self.assertEqual(sum(r[1] for r in reports),17000)
        self.assertEqual(sum(r[2] for r in reports),-9000)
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

