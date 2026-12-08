"""CP2102 discovery only; finding/opening a COM port is not a handshake."""
from dataclasses import dataclass


@dataclass(frozen=True)
class Adapter:
    port: str
    serial_number: str | None
    description: str


def candidates(ports=None, preferred_port='COM5', remembered_serial=None):
    if ports is None:
        from serial.tools import list_ports
        ports = list_ports.comports()
    result = []
    for port in ports:
        # A matching COM number alone must never select an unrelated device.
        if (getattr(port, 'vid', None), getattr(port, 'pid', None)) != (0x10C4, 0xEA60):
            continue
        result.append(Adapter(port.device, getattr(port, 'serial_number', None),
                              getattr(port, 'description', '') or 'CP2102'))
    return sorted(result, key=lambda p: (
        not bool(remembered_serial and p.serial_number == remembered_serial),
        p.port.upper() != preferred_port.upper(), p.port.upper()))


def select_candidate(ports=None, preferred_port='COM5', remembered_serial=None):
    found = candidates(ports, preferred_port, remembered_serial)
    if remembered_serial:
        matches = [p for p in found if p.serial_number == remembered_serial]
        if len(matches) == 1:
            return matches[0]
    if len(found) == 1:
        return found[0]
    if len(found) > 1:
        raise RuntimeError('Multiple CP2102 adapters found; select the Teensy adapter')
    return None
