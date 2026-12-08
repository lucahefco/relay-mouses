"""Existing profile-command wire format without automatic EEPROM sync."""
import struct
from .physical_input_protocol import crc16


def command(sequence: int, action: int, slot: int = 0) -> bytes:
    if action not in (2, 3, 4, 7, 8) or not 0 <= slot < 48:
        raise ValueError('Invalid profile command')
    data=bytearray(32)
    data[:4]=bytes((0xC3,0x3C,2,action))
    struct.pack_into('<H',data,4,sequence & 0xFFFF)
    data[6]=slot
    data[28]=255
    struct.pack_into('<H',data,30,crc16(data[:30]))
    return bytes(data)

