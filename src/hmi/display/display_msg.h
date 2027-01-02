// File name is ours; stock name unknown.
//
// DISPLAY_MSG: the 0x1008-byte message VDisplayTask passes by value through
// its queued DISPLAY_MSG signals (QMetaType "DISPLAY_MSG", registered in
// VDisplayTask::Init 0x00065238) and VPageManager hands to every active
// page's OnReceiveMsg. Portable: no Qt.
#ifndef RCD330_HMI_DISPLAY_DISPLAY_MSG_H
#define RCD330_HMI_DISPLAY_DISPLAY_MSG_H

#include <stdint.h>

struct DISPLAY_MSG {
    int32_t type;          // +0x00: kDisplayMsgVmf for proxy notifications
    uint32_t len;          // +0x04: payload bytes + 2 (grp, sub), at most 0xfff
    uint8_t grp;           // +0x08: VMF group
    uint8_t sub;           // +0x09: VMF sub id
    uint8_t data[0xffe];   // +0x0a: VMF payload
};

// Stock DISPLAY_MSG::type values: 3 power (0x00063830), 6 audio (0x00049f24),
// 7 AM/FM (0x00063bd8), 8 media (0x00063e54), 9 BT (0x00063f28).
enum {
    kDisplayMsgPower = 3,
    kDisplayMsgAudio = 6,
    kDisplayMsgVmf = 7,
    kDisplayMsgMedia = 8,
    kDisplayMsgBt = 9,
    kDisplayMsgBap = 10,
    kDisplayMsgService = 11,
    kDisplayMsgDisplay = 14
};

// Body of VDisplayTask::PostSubsystemMsg (0x00063bd8): zeroes *out, then
// type 7, len = min(n + 2, 0xfff), grp / sub, and min(n, 0xffe) payload
// bytes. data == NULL leaves *out untouched and returns false.
bool PackDisplayMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t n, DISPLAY_MSG* out);
// Same build with another message type (0x00063e54 uses kDisplayMsgMedia).
bool PackDisplayMsgType(int32_t type, uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t n,
                        DISPLAY_MSG* out);

#endif // RCD330_HMI_DISPLAY_DISPLAY_MSG_H
