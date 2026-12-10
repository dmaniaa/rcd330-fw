// File name is ours; stock name unknown.
#ifndef RCD330_HMI_MEDIA_FORMAT_H
#define RCD330_HMI_MEDIA_FORMAT_H
#include <stddef.h>
#include <stdint.h>
bool FormatMediaTime(uint32_t seconds,bool has_hours,char* out,size_t out_sz);
uint16_t ComputeMediaProgressWidth(uint32_t elapsed,uint32_t total,uint16_t bar_max_w);
size_t DecodeMediaTextBytes(const uint8_t* raw,size_t len,uint8_t encoding_hint,uint32_t* out,size_t max_chars);

// VMediaMainOverview helpers (portable; names are ours). Stock builds these
// strings with QString inline in each caller.

// Progress bar geometry of screen 0x52: origin x 0x80, width 0x209.
enum { kMediaProgressX = 0x80, kMediaProgressY = 0x14a, kMediaProgressW = 0x209 };

// Elapsed text (playtime case of 0x00072b88, 0x0006e19c): "[H:]M:SS " with
// the minutes zero-padded only after an hour and a trailing space.
void FormatMediaElapsedText(int h, int m, int s, char* out, size_t out_sz);
// Remaining text (0x00070588, 0x0006e19c): "-[H:]M:SS", "--:--" when total
// is 0 and "-0:00" once elapsed reaches total. *rem_h / *rem_m (may be NULL)
// get the remaining hours / minutes (0 when nothing remains).
void FormatMediaRemainingText(int total, int elapsed, char* out, size_t out_sz, int* rem_h, int* rem_m);
// Progress fill width (0x00070588): ceil(elapsed * 0x209 / total), 0 when
// total is 0.
int MediaProgressFill(int elapsed, int total);
// Seek target (0x0006e19c) of a progress bar touch at x: 0 up to x 0x80,
// ceil((x - 0x80) * total / 0x209) up to 0x289, else total.
uint32_t MediaSeekSeconds(int x, int total);
// 0x0006e104: x of node 0x41000052 by the remaining hours / minutes; false
// when stock leaves it.
bool MediaRemainingLabelX(int rem_h, int rem_m, int16_t* x);
// updatePlayMode (0x000683fc) for USB / SD: play mode -> select indices of
// the mix (+0x11b0) and repeat (+0x11ac) buttons, -1 to leave one; false
// for the modes stock ignores.
bool MediaPlayModeIndices(uint8_t play_mode, int* mix, int* repeat);
#endif
