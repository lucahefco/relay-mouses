#!/usr/bin/env python3
"""Install or remove the V9.3 Generic Mouse 16-bit Teensyduino overlay.

The overlay is intentionally pinned to Teensyduino 1.62.0. It keeps PJRC's
real Teensy VID/PID family and version behavior; it never copies another
manufacturer's identifiers. Original core files are backed up before editing.
"""

from __future__ import annotations

import argparse
import os
import shutil
import sys
from pathlib import Path


SUPPORTED_VERSION = "1.62.0"
BACKUP_SUFFIX = ".generic_mouse16.original"
MARKER = "V9.3 GENERIC_MOUSE16"

# Runtime branding only: retain the complete factory MAC0 word, without hashing,
# randomization, persistent writes or impersonating another manufacturer's device.
SERIAL_INIT = """#if defined(USB_GENERIC_MOUSE16)
\t// Relay serial: stable per board and across rebuilds; bootloader is unchanged.
\tconst char prefix[] = "RELAY-";
\tconst char hex[] = "0123456789ABCDEF";
\tconst uint32_t identity = HW_OCOTP_MAC0;
\tfor (uint32_t n = 0; n < 6; ++n)
\t\tusb_string_serial_number_default.wString[n] = prefix[n];
\tfor (uint32_t n = 0; n < 8; ++n)
\t\tusb_string_serial_number_default.wString[6 + n] = hex[(identity >> (28 - 4 * n)) & 15];
\tusb_string_serial_number_default.bLength = 30;
\treturn;
#endif
"""

BOARDS_ANCHOR = """teensy41.menu.usb.hid.fake_serial=teensy_gateway
"""
BOARDS_INSERT = """teensy41.menu.usb.hid.fake_serial=teensy_gateway
# V9.3 GENERIC_MOUSE16 BEGIN
teensy41.menu.usb.genericmouse16=Generic Mouse 16-bit
teensy41.menu.usb.genericmouse16.build.usbtype=USB_GENERIC_MOUSE16
teensy41.menu.usb.genericmouse16.upload_port.usbtype=USB_GENERIC_MOUSE16
teensy41.menu.usb.genericmouse16.fake_serial=teensy_gateway
# V9.3 GENERIC_MOUSE16 END
"""

HEADER_ANCHOR = """#elif defined(USB_HID)
"""
HEADER_INSERT = """#elif defined(USB_GENERIC_MOUSE16)
  // V9.3 GENERIC_MOUSE16: honest PJRC/Teensy identity, dedicated mouse HID.
  // PID 0x0482 is PJRC's existing Teensyduino HID product family on Teensy.
  #define VENDOR_ID             0x16C0
  #define PRODUCT_ID            0x0482
  #define BCD_DEVICE            0x0017  // Relay 0.1.7: BCD MMmp (major/minor/patch)
  #define MANUFACTURER_NAME     {'R','e','l','a','y',' ','M','o','u','s','e','s'}
  #define MANUFACTURER_NAME_LEN 12
  #define PRODUCT_NAME          {'R','e','l','a','y',' ','M','o','u','s','e'}
  #define PRODUCT_NAME_LEN      11
  #define EP0_SIZE              64
  #define NUM_ENDPOINTS         2
  #define NUM_USB_BUFFERS       18
  #define NUM_INTERFACE         1
  #define MOUSE_INTERFACE       0
  #define MOUSE_ENDPOINT        2
  #define MOUSE_SIZE            8
  #define MOUSE_INTERVAL        1
  // Runtime exposes only the mouse. UART Serial1 remains independent.
  #define ENDPOINT2_CONFIG      ENDPOINT_RECEIVE_UNUSED + ENDPOINT_TRANSMIT_INTERRUPT

#elif defined(USB_HID)
"""

DESC_START_ANCHOR = """#ifdef MOUSE_INTERFACE
// Mouse Protocol 1, HID 1.11 spec, Appendix B, page 59-60, with wheel extension
"""
DESC_START_INSERT = """#ifdef MOUSE_INTERFACE
#if defined(USB_GENERIC_MOUSE16)
// V9.3 GENERIC_MOUSE16: 5 buttons, signed relative int16 X/Y, int8 wheel.
// There is one input report, so no report ID byte is used.
static uint8_t mouse_report_desc[] = {
        0x05, 0x01,             // Usage Page (Generic Desktop)
        0x09, 0x02,             // Usage (Mouse)
        0xA1, 0x01,             // Collection (Application)
        0x05, 0x09,             //   Usage Page (Button)
        0x19, 0x01,             //   Usage Minimum (Button 1)
        0x29, 0x05,             //   Usage Maximum (Button 5)
        0x15, 0x00,             //   Logical Minimum (0)
        0x25, 0x01,             //   Logical Maximum (1)
        0x75, 0x01,             //   Report Size (1)
        0x95, 0x05,             //   Report Count (5)
        0x81, 0x02,             //   Input (Data, Variable, Absolute)
        0x75, 0x03,             //   Report Size (3)
        0x95, 0x01,             //   Report Count (1)
        0x81, 0x03,             //   Input (Constant, Variable, Absolute)
        0x05, 0x01,             //   Usage Page (Generic Desktop)
        0x09, 0x30,             //   Usage (X)
        0x09, 0x31,             //   Usage (Y)
        0x16, 0x01, 0x80,       //   Logical Minimum (-32767)
        0x26, 0xFF, 0x7F,       //   Logical Maximum (32767)
        0x75, 0x10,             //   Report Size (16)
        0x95, 0x02,             //   Report Count (2)
        0x81, 0x06,             //   Input (Data, Variable, Relative)
        0x09, 0x38,             //   Usage (Wheel)
        0x15, 0x81,             //   Logical Minimum (-127)
        0x25, 0x7F,             //   Logical Maximum (127)
        0x75, 0x08,             //   Report Size (8)
        0x95, 0x01,             //   Report Count (1)
        0x81, 0x06,             //   Input (Data, Variable, Relative)
        0xC0                    // End Collection
};
#else
// Mouse Protocol 1, HID 1.11 spec, Appendix B, page 59-60, with wheel extension
"""

DESC_END_ANCHOR = """        0xC0                            // End Collection
};
#endif

#ifdef JOYSTICK_INTERFACE
"""
DESC_END_INSERT = """        0xC0                            // End Collection
};
#endif  // USB_GENERIC_MOUSE16
#endif

#ifdef JOYSTICK_INTERFACE
"""


def candidate_roots() -> list[Path]:
    roots: list[Path] = []
    local_app_data = os.environ.get("LOCALAPPDATA")
    if local_app_data:
        roots.append(Path(local_app_data) / "Arduino15/packages/teensy/hardware/avr")
    roots.append(Path.home() / "Library/Arduino15/packages/teensy/hardware/avr")
    roots.append(Path.home() / ".arduino15/packages/teensy/hardware/avr")
    return roots


def find_platform_root(explicit: str | None) -> Path:
    if explicit:
        root = Path(explicit).expanduser().resolve()
        if root.name == SUPPORTED_VERSION:
            return root
        return root / SUPPORTED_VERSION
    matches: list[Path] = []
    for candidate in candidate_roots():
        version_root = (candidate / SUPPORTED_VERSION).resolve()
        if version_root.is_dir() and version_root not in matches:
            matches.append(version_root)
    if len(matches) != 1:
        raise RuntimeError(
            "Could not identify exactly one Teensyduino 1.62.0 platform. "
            "Pass --root followed by its avr folder or 1.62.0 folder."
        )
    return matches[0]


CONFIG_ANCHOR = """        0,                                      // iConfiguration
        0xC0,                                   // bmAttributes
        50,                                     // bMaxPower
"""
INTERFACE_ANCHOR = """        0x00,                                   // bInterfaceProtocol (0x02 = Mouse)
        0,                                      // iInterface
"""

def string_definition(symbol: str, text: str) -> str:
    chars = ','.join(repr(c) for c in text)
    return f"PROGMEM const struct usb_string_descriptor_struct {symbol} = {{{2 + 2 * len(text)}, 3, {{{chars}}}}};\n"

RELAY_LABELS = "#if defined(USB_GENERIC_MOUSE16)\n" + string_definition('relay_configuration_name', 'Relay Mouse Configuration') + string_definition('relay_interface_name', 'Relay Mouse Input') + "#endif\n"

def target_files(root: Path) -> list[tuple[Path, str, str]]:
    return [
        (root / "boards.txt", BOARDS_ANCHOR, BOARDS_INSERT),
        (root / "cores/teensy4/usb_desc.h", HEADER_ANCHOR, HEADER_INSERT),
        (root / "cores/teensy4/usb_desc.c", DESC_START_ANCHOR, DESC_START_INSERT),
        (root / "cores/teensy4/usb_desc.c", DESC_END_ANCHOR, DESC_END_INSERT),
        (root / "cores/teensy4/usb_desc.c", CONFIG_ANCHOR,
         "#if defined(USB_GENERIC_MOUSE16)\n        4, // iConfiguration: Relay Mouse Configuration\n        0x80, // USB bus powered, no remote wakeup\n        50, // existing 100 mA budget; peak consumption remains unmeasured\n#else\n" + CONFIG_ANCHOR + "#endif\n"),
        (root / "cores/teensy4/usb_desc.c", INTERFACE_ANCHOR,
         INTERFACE_ANCHOR.replace("        0,                                      // iInterface\n", "#if defined(USB_GENERIC_MOUSE16)\n        5, // iInterface: Relay Mouse Input\n#else\n        0,                                      // iInterface\n#endif\n")),
        (root / "cores/teensy4/usb_desc.c", "//   Descriptors List\n", "//   Descriptors List\n" + RELAY_LABELS),
        (root / "cores/teensy4/usb_desc.c", "        {0x0303, 0x0409, (const uint8_t *)&usb_string_serial_number, 0},\n",
         "        {0x0303, 0x0409, (const uint8_t *)&usb_string_serial_number, 0},\n#if defined(USB_GENERIC_MOUSE16)\n        {0x0304, 0x0409, (const uint8_t *)&relay_configuration_name, 0},\n        {0x0305, 0x0409, (const uint8_t *)&relay_interface_name, 0},\n#endif\n"),
        (root / "cores/teensy4/usb_desc.c",
         "        {0,0,0,0,0,0,0,0,0,0}\n};",
         "#if defined(USB_GENERIC_MOUSE16)\n        {0,0,0,0,0,0,0,0,0,0,0,0,0,0}\n#else\n        {0,0,0,0,0,0,0,0,0,0}\n#endif\n};"),
        (root / "cores/teensy4/usb_desc.c", "void usb_init_serialnumber(void)\n{\n",
         "void usb_init_serialnumber(void)\n{\n" + SERIAL_INIT),
        (root / "cores/teensy4/usb_serial.h",
         "#if (defined(CDC_STATUS_INTERFACE) && defined(CDC_DATA_INTERFACE)) || defined(USB_DISABLED)",
         "#if (defined(CDC_STATUS_INTERFACE) && defined(CDC_DATA_INTERFACE)) || defined(USB_DISABLED) || defined(USB_GENERIC_MOUSE16)"),
        (root / "cores/teensy4/usb_serial.h", "#if !defined(USB_DISABLED)",
         "// V9.3 GENERIC_MOUSE16: use the existing no-op Serial class, no USB interface.\n#if !defined(USB_DISABLED) && !defined(USB_GENERIC_MOUSE16)"),
        (root / "cores/teensy4/usb_inst.cpp", "#ifdef USB_DISABLED\nusb_serial_class Serial;",
         "// V9.3 GENERIC_MOUSE16: instantiate only the no-op compatibility sink.\n#if defined(USB_DISABLED) || defined(USB_GENERIC_MOUSE16)\nusb_serial_class Serial;"),
        (root / "cores/teensy4/yield.cpp",
         "\tif (check_flags & YIELD_CHECK_USB_SERIAL) {\n\t\tif (Serial.available()) serialEvent();\n\t}",
         "// V9.3 GENERIC_MOUSE16: no USB serial event exists in mouse-only mode.\n#if !defined(USB_GENERIC_MOUSE16)\n\tif (check_flags & YIELD_CHECK_USB_SERIAL) {\n\t\tif (Serial.available()) serialEvent();\n\t}\n#endif"),
    ]


def install(root: Path) -> None:
    if root.name != SUPPORTED_VERSION:
        raise RuntimeError(f"Only Teensyduino {SUPPORTED_VERSION} is supported: {root}")

    paths = {item[0] for item in target_files(root)}
    for path in paths:
        if not path.is_file():
            raise RuntimeError(f"Required Teensyduino file is missing: {path}")

    contents = {path: path.read_text(encoding="utf-8") for path in paths}
    # Validate every replacement before writing any file.
    updated = dict(contents)
    for path, anchor, replacement in target_files(root):
        expected = 2 if anchor in (CONFIG_ANCHOR, INTERFACE_ANCHOR) else 1
        if updated[path].count(replacement) == expected:
            continue
        if path.name == 'usb_desc.h' and '#elif defined(USB_GENERIC_MOUSE16)' in updated[path]:
            start=updated[path].index('#elif defined(USB_GENERIC_MOUSE16)')
            end=updated[path].index(HEADER_ANCHOR,start)+len(HEADER_ANCHOR)
            updated[path]=updated[path][:start]+HEADER_INSERT+updated[path][end:]
            continue
        if updated[path].count(anchor) != expected:
            raise RuntimeError(f"Expected {expected} compatible anchor(s) in {path}")
        updated[path] = updated[path].replace(anchor, replacement, expected)

    for path in paths:
        backup = path.with_name(path.name + BACKUP_SUFFIX)
        if not backup.exists():
            shutil.copy2(path, backup)
    for path, text in updated.items():
        if text != contents[path]:
            path.write_text(text, encoding="utf-8", newline="")
    print(f"Installed Generic Mouse 16-bit overlay in {root}")
    print("Restart Arduino IDE, then select Tools > USB Type > Generic Mouse 16-bit.")


def remove(root: Path) -> None:
    paths = {item[0] for item in target_files(root)}
    missing = []
    for path in paths:
        backup = path.with_name(path.name + BACKUP_SUFFIX)
        if not backup.is_file():
            missing.append(str(backup))
    if missing:
        raise RuntimeError("Cannot restore; backup file(s) missing:\n" + "\n".join(missing))
    for path in paths:
        backup = path.with_name(path.name + BACKUP_SUFFIX)
        shutil.copy2(backup, path)
    print(f"Restored original Teensyduino files in {root}")


def status(root: Path) -> None:
    paths = {item[0] for item in target_files(root)}
    state = []
    for path in sorted(paths):
        text = path.read_text(encoding="utf-8") if path.is_file() else ""
        state.append((path, MARKER in text))
    for path, installed in state:
        print(f"{'installed' if installed else 'original ':9}  {path}")
    if not all(installed for _, installed in state):
        raise RuntimeError("Overlay is not fully installed.")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("install", "remove", "status"),
                        nargs="?", default="status")
    parser.add_argument("--root", help="Teensyduino avr or 1.62.0 directory")
    args = parser.parse_args()
    try:
        root = find_platform_root(args.root)
        {"install": install, "remove": remove, "status": status}[args.action](root)
        return 0
    except Exception as error:  # clear, beginner-readable failure without partial edits
        print(f"ERROR: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
