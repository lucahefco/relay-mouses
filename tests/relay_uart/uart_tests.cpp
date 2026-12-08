#include "teensy/uart_receiver.h"
#include <vector>
#include <iostream>
#include <cstdlib>
using Bytes=std::vector<std::uint8_t>;
std::vector<relay::PhysicalInput> physical;
void check(bool pass,const char* why) {if(!pass){std::cerr<<why<<'\n';std::exit(1);}}
void callback(const relay::PhysicalInput& p,std::uint32_t) {physical.push_back(p);}
void crc(Bytes& b) {auto c=relay::crc16(b.data(),b.size()-2);b[b.size()-2]=c&255;b.back()=c>>8;}
Bytes motion(unsigned seq) {
  Bytes b(22);b[0]=0xd4;b[1]=0x4d;b[2]=1;b[3]=1;b[4]=seq;
  // Embedded magic must never split a CRC-valid physical frame.
  b[8]=0xa5;b[9]=0x5a;b[12]=0xc3;b[13]=0x3c;b[18]=1;crc(b);return b;
}
Bytes profile(bool v2,unsigned seq) {
  Bytes b(v2?32:16);b[0]=0xc3;b[1]=0x3c;b[2]=v2?2:1;b[3]=1;b[4]=seq;b[6]=7;b[7]=0x1f;b[8]=123;
  if(v2){b[14]=0x10;b[15]=0x27;b[16]=89;b[28]=3;}crc(b);return b;
}
void feed(teensy_proxy::UartReceiver& r,const Bytes& b) {for(auto v:b)r.ingestByte(v,123);}
void mixed() {
  teensy_proxy::UartReceiver r;r.setPhysicalCallback(callback);physical.clear();
  feed(r,motion(1));feed(r,profile(false,2));feed(r,motion(3));feed(r,profile(true,4));
  check(physical.size()==2 && physical[0].sequence==1 && physical[1].sequence==3,"interleaved physical packets lost");
  teensy_proxy::ProfileCommand p;
  check(r.getProfileCommand(&p)&&p.version==1&&p.sequence==2&&p.profile_index==7&&p.strength==1.23,"profile v1 compatibility");
  check(r.getProfileCommand(&p)&&p.version==2&&p.sequence==4&&p.profile_id==89&&p.vision_scale==1.0,"profile v2 compatibility");
  check(!r.hasPacket(123)&&r.stats().bytes_received==92,"physical delivered as vision or wrong byte accounting");
}
void truncation() {
  const std::vector<Bytes> old={motion(11),profile(false,12),profile(true,13),Bytes(58,0)};
  unsigned cases=0;
  for(auto damaged:old) {
    if(damaged.size()==58){damaged[0]=0xa5;damaged[1]=0x5a;}
    for(unsigned cut=1;cut<damaged.size();++cut) {
      teensy_proxy::UartReceiver r;r.setPhysicalCallback(callback);physical.clear();
      Bytes stream(damaged.begin(),damaged.begin()+cut);
      auto good=motion(42);stream.insert(stream.end(),good.begin(),good.end());
      // Enough subsequent traffic to force any longer damaged frame to close.
      auto p=profile(true,43);stream.insert(stream.end(),p.begin(),p.end());
      stream.insert(stream.end(),good.begin(),good.end());
      feed(r,stream);
      check(physical.size()==2 && physical[0].sequence==42 && physical[1].sequence==42,"truncated frame swallowed following physical frame");
      teensy_proxy::ProfileCommand cmd;check(r.getProfileCommand(&cmd)&&cmd.sequence==43,"truncation swallowed profile");
      check(!r.hasPacket(123)&&r.stats().bytes_received==stream.size(),"resync accidentally produced vision or inflated byte count");++cases;
    }
  }
  std::cout<<cases<<" truncation positions passed\n";
}
void corruption() {
  for(auto original:{motion(9),profile(false,9),profile(true,9)}) for(unsigned i=2;i<original.size();++i) {
    teensy_proxy::UartReceiver r;r.setPhysicalCallback(callback);physical.clear();
    auto bad=original;bad[i]^=0x40;feed(r,bad);feed(r,motion(77));
    // A damaged payload may contain a longer packet's magic: close that
    // candidate with harmless bytes so its nested valid frame can be recovered.
    feed(r,Bytes(58,0));
    check(physical.size()==1&&physical[0].sequence==77,"corruption not rejected or next packet lost");
    teensy_proxy::ProfileCommand p;check(!r.getProfileCommand(&p),"corrupt profile accepted");
    check(!r.hasPacket(123),"corrupt packet delivered as vision");
  }
}
void newCommands() {
  teensy_proxy::UartReceiver r;
  for(unsigned action:{7U,8U}) {
    auto b=profile(true,action);b[3]=action;crc(b);feed(r,b);
    teensy_proxy::ProfileCommand p;
    check(r.getProfileCommand(&p)&&p.command_type==action,"catalog/next command rejected");
  }
  auto b=profile(true,9);b[3]=9;crc(b);feed(r,b);
  teensy_proxy::ProfileCommand p;check(!r.getProfileCommand(&p),"unknown command accepted");
}
int main(){mixed();truncation();corruption();newCommands();std::cout<<"PASS UART multiplexing, corruption, truncation, catalog/next, no accidental vision\n";}

