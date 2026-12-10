// File name is ours; stock name unknown.
#include "display/display_msg.h"

#include <string.h>

namespace {

const uint32_t kMaxLen = 0xfff;
const uint32_t kMaxPayload = sizeof(((DISPLAY_MSG*)0)->data);  // 0xffe

// Stock DISPLAY_MSG size: the 0x1008-byte memset in 0x00063bd8.
typedef char DisplayMsgSizeCheck[sizeof(DISPLAY_MSG) == 0x1008 ? 1 : -1];

}  // namespace

// Message build of 0x00063bd8 (VDisplayTask::PostSubsystemMsg), split out so
// host tests can pin it.
bool PackDisplayMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t n, DISPLAY_MSG* out) {
    return PackDisplayMsgType(kDisplayMsgVmf, grp, sub, data, n, out);
}

bool PackDisplayMsgType(int32_t type, uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t n,
                        DISPLAY_MSG* out) {
    if (data == 0 || out == 0) return false;
    memset(out, 0, sizeof(*out));
    out->type = type;
    out->len = static_cast<uint32_t>(n) + 2;
    if (out->len > kMaxLen) out->len = kMaxLen;
    out->grp = grp;
    out->sub = sub;
    uint32_t copy = n;
    if (copy > kMaxPayload) copy = kMaxPayload;
    memcpy(out->data, data, copy);
    return true;
}
