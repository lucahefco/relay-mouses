"""Compile and exercise the exact serial initializer inserted into the core."""
import argparse
from pathlib import Path
import subprocess
from install_generic_mouse16 import SERIAL_INIT

parser = argparse.ArgumentParser()
parser.add_argument('--cmake', default='cmake')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1] / 'tests/relay_serial_generated'
root.mkdir(parents=True, exist_ok=True)
source = r'''
#include <cstdint>
#include <cstdio>
#include <string>
#include <set>
uint32_t HW_OCOTP_MAC0;
struct Descriptor {
 uint8_t bLength = 12, bDescriptorType = 3;
 uint16_t wString[14] = {};
 uint32_t guard = 0x12345678;
} usb_string_serial_number_default;
#define USB_GENERIC_MOUSE16
void initialize() {
''' + SERIAL_INIT + r'''
}
std::string serial() {
 initialize();
 if (usb_string_serial_number_default.bLength != 30 ||
     usb_string_serial_number_default.bDescriptorType != 3 ||
     usb_string_serial_number_default.guard != 0x12345678) return "INVALID";
 std::string result;
 for (auto c : usb_string_serial_number_default.wString) result += char(c);
 return result;
}
int main() {
 std::set<std::string> seen;
 for (uint32_t n = 0; n < 4096; ++n) {
   HW_OCOTP_MAC0 = n;
   char expected[15];
   std::snprintf(expected, sizeof(expected), "RELAY-%08X", unsigned(n));
   if (serial() != expected || serial() != expected || !seen.insert(serial()).second) return 1;
 }
 HW_OCOTP_MAC0 = 0xFFFFFFFF;
 if (serial() != "RELAY-FFFFFFFF") return 2;
 HW_OCOTP_MAC0 = 0;
 if (serial() != "RELAY-00000000") return 3;
 std::puts("PASS serial: exact format, full ID, repeatability, distinct IDs, length and buffer bounds");
}
'''
(root / 'serial.cpp').write_text(source)
(root / 'CMakeLists.txt').write_text('cmake_minimum_required(VERSION 3.20)\nproject(relay_serial LANGUAGES CXX)\nadd_executable(serial_test serial.cpp)\n')
subprocess.run([args.cmake, '-S', str(root), '-B', str(root/'build')], check=True)
subprocess.run([args.cmake, '--build', str(root/'build'), '--config', 'Release'], check=True)
subprocess.run([str(root/'build/Release/serial_test.exe')], check=True)
