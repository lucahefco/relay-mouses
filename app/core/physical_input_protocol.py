"""Lossless integer mouse transport, deliberately separate from vision packets.

Wire records are 22 bytes, little endian, CRC-16/CCITT-FALSE protected.
Sequence numbers are per connection. Session establishment and stale-link
release belong to the transport, not this stateless codec.
"""
from dataclasses import dataclass
import struct

MAGIC = b'\xD4\x4D'
VERSION = 1
MOTION = 1
HEARTBEAT = 2
RELEASE = 3
SESSION_START = 4
BODY = struct.Struct('<2sBBIiihBB')
PACKET_SIZE = BODY.size + 2


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ (0x1021 if crc & 0x8000 else 0)) & 0xFFFF
    return crc


@dataclass(frozen=True)
class PhysicalInput:
    sequence: int
    dx: int = 0
    dy: int = 0
    wheel: int = 0
    buttons: int = 0
    kind: int = MOTION

    def encode(self) -> bytes:
        if self.kind not in (MOTION, HEARTBEAT, RELEASE, SESSION_START):
            raise ValueError('Unknown physical input record')
        if not 0 <= self.buttons <= 31:
            raise ValueError('Only five physical mouse buttons are supported')
        if self.kind != MOTION and (self.dx or self.dy or self.wheel):
            raise ValueError('Control records cannot carry movement')
        if self.kind in (RELEASE, SESSION_START) and self.buttons:
            raise ValueError('Release/start records cannot hold buttons')
        body = BODY.pack(MAGIC, VERSION, self.kind, self.sequence,
                         self.dx, self.dy, self.wheel, self.buttons, 0)
        return body + struct.pack('<H', crc16(body))

    @classmethod
    def decode(cls, packet: bytes):
        if len(packet) != PACKET_SIZE:
            raise ValueError('Wrong physical record size')
        body = packet[:-2]
        if crc16(body) != struct.unpack('<H', packet[-2:])[0]:
            raise ValueError('Physical record checksum mismatch')
        magic, version, kind, seq, dx, dy, wheel, buttons, reserved = BODY.unpack(body)
        if magic != MAGIC or version != VERSION or reserved != 0:
            raise ValueError('Unsupported physical record header')
        result = cls(seq, dx, dy, wheel, buttons, kind)
        result.encode()  # Apply identical semantic validation in both directions.
        return result
