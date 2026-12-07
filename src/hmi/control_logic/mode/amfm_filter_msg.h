// File name is ours; stock name unknown.
//
// FILTER_MSG build of VControlTask::AMFMsubsystemNotifyMsg (0x0003098c) for
// a group 0x6f tuner notification, split out so host tests can pin it.
// Portable: no Qt.
#ifndef RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_FILTER_MSG_H
#define RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_FILTER_MSG_H

#include <stdint.h>

#include "control_logic/mode/vbasefilter.h"

// Group 0x6f items that 0x0003098c maps to a FILTER_MSG para[1] kind.
enum {
    kAmfmNotifyStatus = 0x3d,       // kind 1, payload copied to para[2..]
    kAmfmNotifyBandChanged = 0x3e,  // kind 0 (the caller switches the audio source)
    kAmfmNotifyPresets = 0x3f,      // kind 2, payload copied to para[2..]
    kAmfmNotifyList = 0x40          // kind 3, no payload
};

// Resets *out to {kFilterNotify, len + 1, {kFilterSubAmfm, kind, ...}}:
// 0x3d -> kind 1 and 0x3f -> kind 2 with data[1..len) copied to para[2..],
// 0x40 -> kind 3, anything else (0x3e included) -> kind 0. Returns data[0],
// or 0 when len is 0.
// DEVIATION: stock reads data[0] and copies len - 1 bytes without checking
// len (len 0 overflows the copy); ours reads only what len covers and copies
// at most kFilterParaSize - 2 bytes (stock 0x1002).
uint8_t PackAmfmFilterMsg(const uint8_t* data, uint16_t len, FILTER_MSG* out);

#endif // RCD330_HMI_CONTROL_LOGIC_MODE_AMFM_FILTER_MSG_H
