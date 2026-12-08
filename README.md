# Relay Mouses

A configurable mouse movement assistance system: physical mouse → Windows
laptop → CP2102 UART → Teensy 4.1 → USB HID mouse on a second computer.

This source snapshot contains the Relay 0.1.4 prototype. It forwards physical
mouse counts, buttons and wheel input and supports optional profile-based
movement/recoil correction and DMR hold-to-repeat at nominal 12 clicks/second.
It does not use a capture card, camera feed or automatic pixel-based profile
selection. Some dormant firmware modules remain from earlier development;
they are included because the current build references them.

## Hardware

- Unmodified PJRC Teensy 4.1 (NXP i.MX RT1062).
- CP2102 USB-to-UART adapter connected to the laptop.
- Adapter TXD → Teensy pin 0 (RX1); RXD → pin 1 (TX1); GND → GND.
- Use 3.3 V logic. Leave adapter power pins disconnected when Teensy uses USB.
- The physical mouse connects to the laptop. Teensy USB connects to the second PC.
- Start with 1000 Hz mouse polling. The current 22-byte, 921600-baud protocol
  cannot sustain an 8000 Hz stream.

No custom PCB is included or claimed to be open hardware. This project is
software for separately obtained commercial development boards and adapters.

## Run the laptop app

This candidate was tested with Windows Python 3.14, PySide6 6.12.1 and pyserial
3.5. Run `Setup Relay.bat` and `Launch Relay.bat` on Windows.
Select the correct adapter and physical mouse, connect, then explicitly start
the bridge. F8 pauses/starts, F9 toggles the engine, F10 selects the next profile
while the window has focus. Existing stored profiles are not overwritten.

The current UI selects stored profiles; it does not provide a profile editor.
Occupied slots, labels and quick order come from firmware. No user profile
files are included in this repository. Session start requires acknowledgement
from 0.1.4+ firmware before the UI reports forwarding.

## Build firmware

Install Arduino CLI and the PJRC Teensy platform 1.62.0 from PJRC's official
distribution. The external core and libraries retain their own licenses.

```text
python tools/install_generic_mouse16.py install
python tools/build_relay.py
```

The overlay backs up core files and enables the five-button, 16-bit mouse
descriptor. See `THIRD_PARTY_NOTICES.txt`. Do not flash an unidentified board.
Software reboot can fail; a brief PROGRAM-button press may be required.

## USB identity

No unique PID has been allocated to this project yet. The prototype currently
retains the Teensy development identity; this is not a claim of exclusive rights
to that VID/PID or permission to reuse it on unrelated commercial hardware.
Application strings currently read Relay Mouses / Relay Mouse. A future approved
allocation can identify the Relay Mouses project. Neither GitHub publication
nor changed display strings assigns a USB ID.

Request for `1209:524D`: https://github.com/pidcodes/pidcodes.github.com/pull/1442
(pending maintainer approval). Firmware retains `16C0:0482`, the stable serial
and development SEREMU interface. Bootloader identity is unchanged.

## Validation and limitations

Targeted native tests cover DMR cadence, recoil-per-click correspondence,
short taps, releases, output scheduling, clock rollover and USB backpressure.
The 0.1.4 candidate has compiled for Teensy 4.1 but is not yet verified flashed
or tested end-to-end on hardware. A 1 kHz scheduling target is not a measured
latency guarantee, and no claim of human-equivalent generated motion is made.

Session acknowledgement, explicit selection results, firmware profile discovery,
active-slot synchronization and a pause/write race are addressed. Raw Input
structures and buffers are reused; physical counts remain unchanged. Targeted
transport, Qt UI, Raw Input, UART, output and packaging checks pass. Build
provenance records source/core hashes and CLI identity. Hardware USB stalls,
real end-to-end latency and sustained 1000 Hz during UI interaction still need
live measurement. A dedicated capture thread and dormant-code removal remain
follow-ups; neither is claimed complete.

```text
cmake -S . -B build
cmake --build build --config Release --target dmr_repeat_tests proxy_tests
ctest --test-dir build -C Release -R dmr_repeat_tests --output-on-failure
```

## License

Original project code is offered under MIT; see `LICENSE`. External dependencies
and vendor-derived fragments retain their separate notices. No commercial PCB
design or third-party library is relicensed by this repository.

