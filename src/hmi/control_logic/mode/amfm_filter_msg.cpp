// File name is ours; stock name unknown.
#include "control_logic/mode/amfm_filter_msg.h"

#include <string.h>

// Message build of 0x0003098c (VControlTask::AMFMsubsystemNotifyMsg).
uint8_t PackAmfmFilterMsg(const uint8_t* data, uint16_t len, FILTER_MSG* out) {
    out->Reset();
    out->valid = kFilterNotify;
    out->type = static_cast<uint32_t>(len) + 1;
    out->para[0] = kFilterSubAmfm;
    const uint8_t item = (data != 0 && len >= 1) ? data[0] : 0;
    if (item == kAmfmNotifyStatus || item == kAmfmNotifyPresets) {
        out->para[1] = item == kAmfmNotifyStatus ? 1 : 2;
        const size_t kMaxCopy = kFilterParaSize - 2;
        size_t n = len - 1;
        if (n > kMaxCopy) {
            n = kMaxCopy;
        }
        memcpy(&out->para[2], data + 1, n);
    } else if (item == kAmfmNotifyList) {
        out->para[1] = 3;
    }
    return item;
}
