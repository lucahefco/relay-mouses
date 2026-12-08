# Relay Mouses

A configurable mouse movement assistance system: physical mouse → Windows
laptop → CP2102 UART → Teensy 4.1 → USB HID mouse on a second computer.

This source snapshot contains the Relay 0.1.3 prototype. It forwards physical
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

Install Python with compatible PySide6 wheels (the existing laptop setup used
Python 3.11), then run `Setup Relay.bat` and `Launch Relay.bat` on Windows.
Select the correct adapter and physical mouse, connect, then explicitly start
the bridge. F8 pauses/starts, F9 toggles the engine, F10 selects the next profile
while the window has focus. Existing stored profiles are not overwritten.

The current UI selects stored profiles; it does not provide a profile editor.
Old local profile labels can be read if present, but no user profiles are
included in this repository.

## Build firmware

Install Arduino CLI and the PJRC Teensy platform 1.62.0 from PJRC's official
distribution. The external core and libraries retain their own licenses.

```text
python tools/install_generic_mouse16.py install
arduino-cli compile --fqbn teensy:avr:teensy41:usb=genericmouse16,speed=600,opt=o2std,keys=en-us --build-path build_firmware firmware/TeensyHidProxy
```

The overlay backs up core files and enables the five-button, 16-bit mouse
descriptor. See `THIRD_PARTY_NOTICES.txt`. Do not flash an unidentified board.
Software reboot can fail; a brief PROGRAM-button press may be required.

## USB identity

No unique PID has been allocated to this project yet. The prototype currently
retains the Teensy development identity; this is not a claim of exclusive rights
to that VID/PID or permission to reuse it on unrelated commercial hardware.
Application strings currently read Relay / Relay Mouse. A future approved
allocation can identify the Relay Mouses project. Neither GitHub publication
nor changed display strings assigns a USB ID.

## Validation and limitations

Targeted native tests cover DMR cadence, recoil-per-click correspondence,
short taps, releases, output scheduling, clock rollover and USB backpressure.
The 0.1.3 candidate has compiled for Teensy 4.1 but is not yet verified flashed
or tested end-to-end on hardware. A 1 kHz scheduling target is not a measured
latency guarantee, and no claim of human-equivalent generated motion is made.

Known follow-ups: firmware-session acknowledgement in the laptop UI, empty-slot
profile rejection, active-profile synchronization, and capture-thread latency.
Review these before relying on the prototype for unattended use.

```text
cmake -S . -B build
cmake --build build --config Release --target dmr_repeat_tests proxy_tests
ctest --test-dir build -C Release -R dmr_repeat_tests --output-on-failure
```

## License

Original project code is offered under MIT; see `LICENSE`. External dependencies
and vendor-derived fragments retain their separate notices. No commercial PCB
design or third-party library is relicensed by this repository.
