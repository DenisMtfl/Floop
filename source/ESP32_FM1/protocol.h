#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
// SLOOP 3 editor wire protocol, 8-to-7 bits, USB-MIDI 1.0.
namespace wire {
constexpr size_t MAX_SLOT = 81920, HEADER = 512, SENT_HEADER = 480, CHUNK = 384;
constexpr uint8_t SAMPLE = 13, COMPANION = 21, INFO = 1;
inline uint32_t rd32(const uint8_t*p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
inline void wr32(uint8_t*p,uint32_t v){for(int i=0;i<4;i++)p[i]=uint8_t(v>>(8*i));}
inline uint32_t crc32(const uint8_t*p,size_t n){uint32_t c=~0u;for(size_t i=0;i<n;i++){c^=p[i];for(int j=0;j<8;j++) c=(c>>1)^(0xedb88320u & (0u-(c&1u)));}return ~c;}
inline bool validSlot(const uint8_t*p,size_t n){
 if(!p||n<HEADER||n>MAX_SLOT||memcmp(p,"FSMP",4)||p[4]!=1||p[5]||!p[6]||p[6]>16)return false;
 uint32_t len=rd32(p+16);if(len!=n-HEADER||rd32(p+20)!=crc32(p+HEADER,len))return false;
 for(unsigned j=0;j<p[6];j++){auto q=p+32+28*j;uint32_t o=rd32(q),s=rd32(q+4),ls=rd32(q+8),le=rd32(q+12),rate=rd32(q+16);
 if(!s||s>2*MAX_SLOT||o>len||(s+1)/2>len-o||ls>le||le>=s||!rate||rate>(4u<<16)||q[24]>88||q[25]>q[26])return false;}
 return true;
}
inline size_t frame(uint8_t cmd,const uint8_t*p,size_t n,uint8_t*out,size_t cap){
 if(6+(8*n+6)/7>cap)return 0;size_t j=0;uint32_t a=0,b=0;
 out[j++]=0xf0;out[j++]=0x7d;out[j++]=0x53;out[j++]=0x33;out[j++]=cmd;
 for(size_t i=0;i<n;i++){a|=uint32_t(p[i])<<b;b+=8;while(b>=7){out[j++]=a&127;a>>=7;b-=7;}}if(b)out[j++]=a&127;out[j++]=0xf7;return j;
}
inline int decode(const uint8_t*p,size_t n,uint8_t*out,size_t cap,size_t&len){
 len=0;if(n<6||p[0]!=0xf0||p[1]!=0x7d||p[2]!=0x53||p[3]!=0x33||p[n-1]!=0xf7||p[4]>=128)return -1;
 uint32_t a=0,b=0;for(size_t i=5;i<n-1;i++){if(p[i]>=128)return -1;a|=uint32_t(p[i])<<b;b+=7;if(b>=8){if(len==cap)return -1;out[len++]=a&255;a>>=8;b-=8;}}return p[4];
}
inline size_t usbPackets(const uint8_t*p,size_t n,uint8_t*out,size_t cap){
 size_t i=0,j=0;while(i<n){size_t k=n-i<3?n-i:3;if(j+4>cap)return 0;out[j++]=i+k==n?4+k:4;for(size_t a=0;a<3;a++)out[j++]=a<k?p[i+a]:0;i+=k;}return j;
}
}
