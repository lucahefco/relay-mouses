"""Windows Raw Input mouse reader. Captures counts, never cursor coordinates.

Install on the Qt application and register a live window handle. This reader
does not suppress laptop input, open serial ports, or inject mouse events.
The bridge must explicitly select one device before forwarding anything.
"""
from __future__ import annotations

import ctypes
from ctypes import wintypes
import sys
from PySide6.QtCore import QAbstractNativeEventFilter, QObject, Signal

WM_INPUT = 0x00FF
RID_INPUT = 0x10000003
RIDEV_INPUTSINK = 0x100
RIDEV_REMOVE = 0x1
RIDEV_DEVNOTIFY = 0x2000


class Header(ctypes.Structure):
    _fields_ = [('kind', wintypes.DWORD), ('size', wintypes.DWORD),
                ('device', wintypes.HANDLE), ('wparam', wintypes.WPARAM)]


class Mouse(ctypes.Structure):
    _fields_ = [('flags', wintypes.USHORT), ('button_bits', wintypes.ULONG),
                ('raw_buttons', wintypes.ULONG), ('x', wintypes.LONG),
                ('y', wintypes.LONG), ('extra', wintypes.ULONG)]


def decode_buttons(previous: int, flags: int, data: int):
    """Windows button order is left/right/middle/back/forward, like HID."""
    buttons = previous
    for index, (down, up) in enumerate(((1, 2), (4, 8), (16, 32), (64, 128), (256, 512))):
        if flags & down:
            buttons |= 1 << index
        if flags & up:
            buttons &= ~(1 << index)
    # Windows wheel units are 120 per detent; retain fractional units until
    # forwarding, rather than losing high-resolution wheel increments here.
    wheel = ctypes.c_int16(data).value if flags & 0x400 else 0
    return buttons, wheel


class RawMouseSignals(QObject):
    report = Signal(object)  # device, dx, dy, wheel_units, buttons
    error = Signal(str)
    removed = Signal(object)


class RawMouseReader(QAbstractNativeEventFilter):
    def __init__(self):
        super().__init__()
        self.signals = RawMouseSignals()
        self._buttons = {}
        self._registered = False
        self._user32 = None
        self._buffer = ctypes.create_string_buffer(256)
        self._size = wintypes.UINT()

    def register(self, window_handle: int):
        if sys.platform != 'win32':
            raise RuntimeError('Relay raw mouse capture requires Windows')
        if not window_handle:
            raise ValueError('A live application window is required')
        class Device(ctypes.Structure):
            _fields_ = [('usage_page', wintypes.USHORT), ('usage', wintypes.USHORT),
                        ('flags', wintypes.DWORD), ('target', wintypes.HWND)]
        self._device_type = Device
        self._user32 = ctypes.WinDLL('user32', use_last_error=True)
        self._user32.RegisterRawInputDevices.argtypes = [ctypes.POINTER(Device), wintypes.UINT, wintypes.UINT]
        self._user32.RegisterRawInputDevices.restype = wintypes.BOOL
        self._user32.GetRawInputData.argtypes = [wintypes.HANDLE, wintypes.UINT, ctypes.c_void_p,
                                               ctypes.POINTER(wintypes.UINT), wintypes.UINT]
        self._user32.GetRawInputData.restype = wintypes.UINT
        device = Device(1, 2, RIDEV_INPUTSINK | RIDEV_DEVNOTIFY, window_handle)
        if not self._user32.RegisterRawInputDevices(ctypes.byref(device), 1, ctypes.sizeof(Device)):
            raise ctypes.WinError(ctypes.get_last_error())
        self._registered = True

    def close(self):
        if self._registered:
            device = self._device_type(1, 2, RIDEV_REMOVE, None)
            if not self._user32.RegisterRawInputDevices(ctypes.byref(device), 1, ctypes.sizeof(device)):
                raise ctypes.WinError(ctypes.get_last_error())
            self._registered = False
        self._buttons.clear()

    def device_name(self, handle):
        """Read the Windows device path once for explicit receiver selection."""
        if self._user32 is None:
            return f'Device {handle:X}'
        function = self._user32.GetRawInputDeviceInfoW
        function.argtypes = [wintypes.HANDLE, wintypes.UINT, ctypes.c_void_p,
                             ctypes.POINTER(wintypes.UINT)]
        function.restype = wintypes.UINT
        size = wintypes.UINT()
        if function(handle, 0x20000007, None, ctypes.byref(size)) == 0xFFFFFFFF:
            return f'Device {handle:X}'
        if not 0 < size.value < 32768:
            return f'Device {handle:X}'
        buffer = ctypes.create_unicode_buffer(size.value + 1)
        if function(handle, 0x20000007, buffer, ctypes.byref(size)) == 0xFFFFFFFF:
            return f'Device {handle:X}'
        path = buffer.value
        if 'VID_046D&PID_C54D' in path.upper():
            return f'Logitech LIGHTSPEED 046D:C54D · {handle:X}'
        pieces = path.split('#')
        return (pieces[1] if len(pieces) > 1 else path) + f' · {handle:X}'

    def nativeEventFilter(self, event_type, message):
        if not self._registered or bytes(event_type) not in (b'windows_generic_MSG', b'windows_dispatcher_MSG'):
            return False, 0
        msg = wintypes.MSG.from_address(int(message))
        if msg.message == 0x00FE and msg.wParam == 2:
            key = int(msg.lParam)
            self._buttons.pop(key, None)
            self.signals.removed.emit(key)
            return False, 0
        if msg.message != WM_INPUT:
            return False, 0
        try:
            self._read(msg.lParam)
        except Exception as error:
            self.signals.error.emit(str(error))
        # Qt/default processing must still release the system raw-input buffer.
        return False, 0

    def _read(self, handle):
        size = self._size
        size.value = 0
        failed = 0xFFFFFFFF
        if self._user32.GetRawInputData(handle, RID_INPUT, None, ctypes.byref(size), ctypes.sizeof(Header)) == failed:
            raise ctypes.WinError(ctypes.get_last_error())
        if size.value < ctypes.sizeof(Header) or size.value > 65536:
            return
        if size.value > ctypes.sizeof(self._buffer):
            self._buffer = ctypes.create_string_buffer(size.value)
        buffer = self._buffer
        count = self._user32.GetRawInputData(handle, RID_INPUT, buffer, ctypes.byref(size), ctypes.sizeof(Header))
        if count == failed:
            raise ctypes.WinError(ctypes.get_last_error())
        if count < ctypes.sizeof(Header) + ctypes.sizeof(Mouse):
            return
        header = Header.from_buffer(buffer)
        if header.kind != 0 or not header.device:
            return
        mouse = Mouse.from_buffer(buffer, ctypes.sizeof(Header))
        if mouse.flags & 1:  # Absolute devices need a different conversion; never treat as deltas.
            return
        key = int(header.device)
        flags = mouse.button_bits & 0xFFFF
        data = mouse.button_bits >> 16
        buttons, wheel = decode_buttons(self._buttons.get(key, 0), flags, data)
        self._buttons[key] = buttons
        self.signals.report.emit((key, int(mouse.x), int(mouse.y), wheel, buttons))

