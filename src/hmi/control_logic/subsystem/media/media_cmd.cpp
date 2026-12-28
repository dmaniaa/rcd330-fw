// File name is ours; stock name unknown.
#include "control_logic/subsystem/media/media_cmd.h"
#include <string.h>
static MediaVmfMsg msg(uint8_t group,uint8_t sub,const uint8_t* p,uint8_t n) {
    MediaVmfMsg m; memset(&m,0,sizeof(m));
    if (n>12) return m;
    m.bytes[0]=group; m.bytes[1]=sub; m.bytes[3]=n;
    if (n) memcpy(m.bytes + 4, p, n);
    m.len = (uint16_t)(4 + n);
    return m;
}
static MediaVmfMsg c(uint8_t item,const uint8_t* p,uint8_t n) {
    uint8_t b[13]; if(n>12)return msg(0x29,0,0,13); b[0]=item;
    if (n) memcpy(b + 1, p, n);
    return msg(0x29, 0, b, (uint8_t)(n + 1));
}
MediaVmfMsg BuildMediaPlay(uint8_t a,uint8_t d,uint8_t f){uint8_t p[]={a,d,f};return c(3,p,3);}
MediaVmfMsg BuildMediaPause(uint8_t a,uint8_t d){uint8_t p[]={a,d};return c(4,p,2);}
MediaVmfMsg BuildMediaIpodPause(uint8_t ballache, uint8_t context, uint8_t release) {
    const uint8_t payload[] = {ballache, context, release};
    return c(4, payload, sizeof(payload));
}
MediaVmfMsg BuildMediaFf(){uint8_t p[]={0,0};return c(5,p,2);}
MediaVmfMsg BuildMediaRw(){uint8_t p[]={0,0};return c(6,p,2);}
MediaVmfMsg BuildMediaNext(uint8_t a){uint8_t p[]={a,0};return c(8,p,2);}
MediaVmfMsg BuildMediaPrev(uint8_t a){uint8_t p[]={a,0};return c(7,p,2);}
MediaVmfMsg BuildMediaShuffle(uint8_t m,uint8_t a){uint8_t p[]={m,a};return c(0x0c,p,2);}
MediaVmfMsg BuildMediaRepeat(uint8_t m,uint8_t a){uint8_t p[]={m,a};return c(0x0d,p,2);}
MediaVmfMsg BuildMediaBrowsePlay(uint8_t d,uint8_t a){uint8_t p[]={d,a};return c(0x0e,p,2);}
MediaVmfMsg BuildMediaBrowseShuffle(uint8_t a,uint8_t b,uint8_t d,uint8_t e){uint8_t p[]={a,b,d,e};return c(0x0f,p,4);}
MediaVmfMsg BuildMediaBrowseRepeat(uint8_t a,uint8_t b,uint8_t d,uint8_t e){uint8_t p[]={a,b,d,e};return c(0x10,p,4);}
MediaVmfMsg BuildMediaBrowseStart(uint8_t d,uint8_t a,uint8_t b){uint8_t p[]={d,a,b};return c(0x11,p,3);}
MediaVmfMsg BuildMediaBrowseIn(uint8_t d,uint16_t i,uint8_t t,uint8_t a,uint8_t f){uint8_t p[]={d,(uint8_t)(i>>8),(uint8_t)i,t,a,f};return c(0x12,p,6);}
MediaVmfMsg BuildMediaBrowseUpdate(uint8_t d,uint16_t s,uint8_t n){if(n>20)n=20;uint8_t p[]={d,(uint8_t)(s>>8),(uint8_t)s,n};return c(0x13,p,4);}
MediaVmfMsg BuildMediaBrowseBack(uint8_t d,uint8_t a,uint8_t b){uint8_t p[]={d,a,b};return c(0x16,p,3);}
MediaVmfMsg BuildMediaUnmount(uint8_t d){uint8_t p[]={d,0};return c(0x19,p,2);}
MediaVmfMsg BuildMediaDirectSeek(uint32_t seconds, uint8_t ballache) {
    const uint32_t hours = seconds / 3600;
    const uint8_t payload[] = {static_cast<uint8_t>(hours >> 8), static_cast<uint8_t>(hours),
                               0, static_cast<uint8_t>(seconds / 60 % 60),
                               static_cast<uint8_t>(seconds % 60), ballache};
    return c(0x1a, payload, sizeof(payload));
}
MediaVmfMsg BuildMediaAutoModeScope(bool b){uint8_t p[]={static_cast<uint8_t>(b ? 1 : 0)};return c(0x20,p,1);}
MediaVmfMsg BuildMediaNotifyLanguage(uint8_t l){uint8_t p[]={l};return c(0x23,p,1);}
MediaVmfMsg BuildMediaUsbReset(){uint8_t p[]={0,0,0};return c(0x2a,p,3);}
MediaVmfMsg BuildMediaGetMsg(uint8_t i){uint8_t p[]={0x17,0x2a,1,i};return msg(0x28,0x00,p,4);}
MediaVmfMsg BuildMediaPlayModeNotify(uint8_t m){return msg(0x71,1,&m,1);}
MediaVmfMsg BuildMediaAppConnNotify(uint8_t s){return msg(0x71,0x0d,&s,1);}
MediaVmfMsg BuildMediaLoadOrEject(){uint8_t p[]={0,0};return c(0x0b,p,2);}
MediaVmfMsg BuildMediaForceEject(){uint8_t p[]={0,0};return c(0x02,p,2);}
MediaVmfMsg BuildMediaEject(){uint8_t p[]={0,0};return c(0x01,p,2);}
MediaVmfMsg BuildMediaIpodLoadingEnd(){uint8_t p[]={0x16,0x03};return msg(0x2a,0x02,p,2);}
