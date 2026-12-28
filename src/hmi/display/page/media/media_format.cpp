// File name is ours; stock name unknown.
#include "display/page/media/media_format.h"
#include <stdio.h>
#include <string.h>
bool FormatMediaTime(uint32_t s,bool hours,char* out,size_t n){if(!out||!n)return false;if(hours||s>=3600)snprintf(out,n,"%u:%02u:%02u",(unsigned)(s/3600),(unsigned)((s/60)%60),(unsigned)(s%60));else snprintf(out,n,"%02u:%02u",(unsigned)(s/60),(unsigned)(s%60));return true;}
uint16_t ComputeMediaProgressWidth(uint32_t e,uint32_t t,uint16_t w){if(!t)return 0;if(e>t)e=t;return (uint16_t)(((uint64_t)e*w)/t);}
size_t DecodeMediaTextBytes(const uint8_t* s,size_t n,uint8_t enc,uint32_t* out,size_t cap){
    if (!s || !out) return 0;
    size_t i = 0, k = 0;
    bool be = enc == 3;
    if(n>=2&&s[0]==0xff&&s[1]==0xfe){enc=2;be=false;i=2;}
    else if(n>=2&&s[0]==0xfe&&s[1]==0xff){enc=3;be=true;i=2;}
    if (enc == 2 || enc == 3) {
        while (i + 1 < n && k < cap) {
            uint32_t cp = be ? (s[i] << 8) | s[i + 1] : s[i] | (s[i + 1] << 8);
            i += 2;
            if (cp >= 0xd800 && cp <= 0xdbff) {
                uint32_t low = 0;
                if (i + 1 < n)
                    low = be ? (s[i] << 8) | s[i + 1] : s[i] | (s[i + 1] << 8);
                if (low >= 0xdc00 && low <= 0xdfff) {
                    cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                    i += 2;
                } else {
                    cp = 0xfffd;
                }
            } else if (cp >= 0xdc00 && cp <= 0xdfff) {
                cp = 0xfffd;
            }
            out[k++] = cp;
        }
        if (i < n && k < cap) out[k++] = 0xfffd;
        return k;
    }
    if (enc == 1) {
        while (i < n && k < cap) {
            const uint8_t lead = s[i++];
            if (lead < 0x80) {
                out[k++] = lead;
                continue;
            }
            unsigned tail = 0;
            uint32_t cp = 0;
            uint32_t minimum = 0;
            if (lead >= 0xc2 && lead <= 0xdf) {
                tail = 1; cp = lead & 31; minimum = 0x80;
            } else if (lead >= 0xe0 && lead <= 0xef) {
                tail = 2; cp = lead & 15; minimum = 0x800;
            } else if (lead >= 0xf0 && lead <= 0xf4) {
                tail = 3; cp = lead & 7; minimum = 0x10000;
            }
            unsigned read = 0;
            while (read < tail && i + read < n && (s[i + read] & 0xc0) == 0x80) {
                cp = (cp << 6) | (s[i + read] & 0x3f);
                ++read;
            }
            if (!tail || read != tail || cp < minimum || cp > 0x10ffff ||
                (cp >= 0xd800 && cp <= 0xdfff)) {
                out[k++] = 0xfffd;
            } else {
                out[k++] = cp;
                i += tail;
            }
        }
        return k;
    }
    while (i < n && k < cap) out[k++] = s[i++];
    return k;
}

void FormatMediaElapsedText(int h, int m, int s, char* out, size_t out_sz) {
    if (!out || !out_sz) return;
    if (h > 0)
        snprintf(out, out_sz, "%d:%02d:%02d ", h, m, s);
    else
        snprintf(out, out_sz, "%d:%02d ", m, s);
}

void FormatMediaRemainingText(int total, int elapsed, char* out, size_t out_sz, int* rem_h, int* rem_m) {
    int remaining = total - elapsed;
    if (remaining < 1) remaining = 0;
    const int h = remaining / 3600;
    const int m = (remaining % 3600) / 60;
    const int s = remaining % 60;
    if (rem_h) *rem_h = h;
    if (rem_m) *rem_m = m;
    if (!out || !out_sz) return;
    if (total == 0)
        snprintf(out, out_sz, "--:--");
    else if (h > 0)
        snprintf(out, out_sz, "-%d:%02d:%02d", h, m, s);
    else
        snprintf(out, out_sz, "-%d:%02d", m, s);
}

int MediaProgressFill(int elapsed, int total) {
    if (total == 0) return 0;
    const int product = elapsed * kMediaProgressW;
    return product / total + (product % total != 0 ? 1 : 0);
}

uint32_t MediaSeekSeconds(int x, int total) {
    if (x <= kMediaProgressX) return 0;
    if (x - (kMediaProgressX + 1) >= kMediaProgressW) return (uint32_t)total;
    const int product = (x - kMediaProgressX) * total;
    return (uint32_t)(product / kMediaProgressW + (product % kMediaProgressW != 0 ? 1 : 0));
}

bool MediaRemainingLabelX(int rem_h, int rem_m, int16_t* x) {
    if (rem_h == 0) {
        *x = rem_m < 10 ? -29 : -17;
        return true;
    }
    if (rem_h >= 1 && rem_h <= 9) {
        *x = 2;
        return true;
    }
    if (rem_h < 10) return false;
    *x = 15;
    return true;
}

bool MediaPlayModeIndices(uint8_t play_mode, int* mix, int* repeat) {
    switch (play_mode) {
    case 0: *mix = 0; *repeat = 0; return true;
    case 3: case 4: *mix = 1; *repeat = 0; return true;
    case 5: *mix = -1; *repeat = 0; return true;
    case 6: case 7: *mix = 0; *repeat = 1; return true;
    case 8: *mix = 0; *repeat = 3; return true;
    case 9: *mix = 0; *repeat = -1; return true;
    case 10: *mix = 1; *repeat = 3; return true;
    case 11: *mix = 1; *repeat = 1; return true;
    default: return false;
    }
}
