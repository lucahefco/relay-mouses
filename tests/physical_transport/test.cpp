#include "../../firmware/TeensyHidProxy/src/proxy/physical_input_packet.h"
#include <cstdio>
#include <cstdlib>
void require(bool good) { if (!good) std::abort(); }
int main() {
  const std::uint8_t text[]={'1','2','3','4','5','6','7','8','9'};
  require(relay::crc16(text,9)==0x29B1);
  std::uint8_t frame[22]={0xD4,0x4D,1,1,42,0,0,0,0xFF,0xFF,0xFF,0xFF,0x2C,1,0,0,0xFF,0xFF,5,0,0,0};
  auto crc=relay::crc16(frame,20); frame[20]=crc&255; frame[21]=crc>>8;
  relay::PhysicalInput out;
  require(relay::decodePhysical(frame,22,out));
  require(out.x==-1 && out.y==300 && out.wheel==-1 && out.buttons==5 && out.sequence==42);
  for (unsigned bit=0;bit<176;++bit) {
    frame[bit/8]^=1<<(bit%8);
    require(!relay::decodePhysical(frame,22,out));
    frame[bit/8]^=1<<(bit%8);
  }
  relay::PhysicalSession session;
  out.kind=relay::InputKind::Motion; out.sequence=1;
  require(!session.accept(out,0));
  out.kind=relay::InputKind::SessionStart; out.sequence=0xFFFFFFFF;
  require(session.accept(out,10));
  require(!session.accept(out,11));
  out.kind=relay::InputKind::Motion; out.sequence=0;
  require(session.accept(out,12)); // wraparound
  require(!session.accept(out,90)); // duplicate must not refresh timeout
  require(session.expire(112));
  out.sequence=1; require(!session.accept(out,113));
  out.kind=relay::InputKind::SessionStart; require(session.accept(out,114));
  out.kind=relay::InputKind::Release; out.sequence=2;
  require(session.accept(out,115)); require(!session.active());
  std::puts("CRC, decoding, 176 bit corruptions, session/replay/wraparound/timeout checks passed");
}
