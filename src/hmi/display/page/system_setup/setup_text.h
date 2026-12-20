#pragma once

#include "display/display_msg.h"
#include <stdio.h>
#include <string.h>

// The EA and EC lists have nine visible text controls.
inline int SetupFirstLine(int first, int count) {
    return first < 0 || count <= 9 ? 0 : first > count - 9 ? count - 9 : first;
}

// 0x0015b730, 0x0015a704. Only replace fields supplied by this provider.
inline bool SetupVersionText(const DISPLAY_MSG& msg, int row, char* text, size_t size) {
    if (!size || msg.len > sizeof(msg.data) + 2) return false;
    if (msg.type == kDisplayMsgPower && msg.grp == 0xc && msg.sub == 0xa && msg.len >= 71) {
        if (row == 10 || row == 0 || row == 4) {
            const uint8_t* v = msg.data + (row == 10 ? 0 : row == 0 ? 4 : 8);
            snprintf(text, size, "%u.%u.%u.%u", v[0], v[1], v[2], v[3]);
        } else if (row == 11 || row == 12) {
            const uint8_t* v = msg.data + (row == 11 ? 57 : 63);
            snprintf(text, size, "%u.%u.%u_%u%u%u", v[0], v[1], v[2], v[3], v[4], v[5]);
        } else return false;
        return true;
    }
    if (msg.type != 10 || msg.grp != 0x70 || msg.sub != 1 || msg.len < 4 ||
        !((row == 3 && msg.data[0] == 0x67) || (row == 2 && msg.data[0] == 0x68))) return false;
    const size_t n = msg.len - 3;
    if (n >= size) return false;
    memcpy(text, msg.data + 1, n);
    text[n] = 0;
    return true;
}
