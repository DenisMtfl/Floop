#include "../source/ESP32_FM1/protocol.h"
#include <cassert>
#include <cstdio>
#include <vector>
extern "C" {
#include "../source/sloop3/app/edproto.h"
}
int main(int argc,char**argv){
 uint8_t a[700],b[700],usb[1024],out[512],p[512],pk[4];size_t l;uint32_t n;
 for(unsigned len=0;len<=482;len++){
  for(unsigned j=0;j<len;j++)p[j]=uint8_t(j*37+len);
  size_t m=wire::frame(13,p,len,a,sizeof a);assert(m==ed_frame(13,p,len,b,sizeof b));assert(!memcmp(a,b,m));
  assert(wire::decode(b,m,out,sizeof out,l)==13&&l==len&&!memcmp(out,p,len));
  assert(ed_parse(a,m,out,sizeof out,&n)==13&&n==len&&!memcmp(out,p,len));
  size_t bytes=wire::usbPackets(a,m,usb,sizeof usb),z=0;for(size_t i=0;i<m;){i+=ed_usb_packet(a,m,i,pk);assert(!memcmp(pk,usb+z,4));z+=4;}assert(z==bytes);
 }
 std::vector<uint8_t>s(516);memcpy(s.data(),"FSMP",4);s[4]=1;s[6]=1;wire::wr32(s.data()+16,4);
 wire::wr32(s.data()+36,8);wire::wr32(s.data()+40,7);wire::wr32(s.data()+44,7);wire::wr32(s.data()+48,65536);s[58]=127;
 wire::wr32(s.data()+20,wire::crc32(s.data()+512,4));assert(wire::validSlot(s.data(),s.size()));s[515]^=1;assert(!wire::validSlot(s.data(),s.size()));
 if(argc>1){FILE*f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);s.resize(ftell(f));rewind(f);assert(fread(s.data(),1,s.size(),f)==s.size());fclose(f);assert(wire::validSlot(s.data(),s.size()));}
 puts("PASS: 483 frame lengths, USB MIDI packets, bidirectional parser, FSMP CRC and bounds");
}
