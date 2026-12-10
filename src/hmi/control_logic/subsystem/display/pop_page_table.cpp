// File name is ours; stock name unknown.
#include "control_logic/subsystem/display/pop_page_table.h"

namespace {

// Generated from the 5624_vw opt/hmi popup table (VA 0x00967a68).
const uint16_t kAutoCloseMs[VPopPage::kCount] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x00
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x0a
    0, 2000, 2000, 0, 0, 0, 2000, 2000, 0, 2000,  // 0x14
    2000, 0, 5000, 0, 2000, 2000, 2000, 2000, 0, 0,  // 0x1e
    0, 0, 10000, 0, 0, 0, 0, 0, 5000, 0,  // 0x28
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x32
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x3c
    0, 0, 0, 0, 0, 0, 0, 0, 0, 5000,  // 0x46
    5000, 5000, 5000, 0, 0, 0, 0, 0, 0, 0,  // 0x50
    0, 5000, 0, 0, 10000, 0, 0, 0, 0, 0,  // 0x5a
    10000, 0, 0, 0, 0, 10000, 10000, 0, 0, 10000,  // 0x64
    5000, 2000, 0, 2000, 0, 0, 0, 2000, 0, 0,  // 0x6e
    0, 5000, 5000, 0, 0, 15000, 0, 0, 0, 2000,  // 0x78
    0, 0, 0, 0, 0, 0, 2000, 2000, 2000, 5000,  // 0x82
    0, 0, 0, 0, 0, 0, 0, 0, 5000, 2000,  // 0x8c
    5000, 0, 0, 0, 0, 2000, 5000, 20000, 0, 0,  // 0x96
    2000, 0, 0, 0, 5000, 0, 0, 2000, 0, 0,  // 0xa0
    0, 10000, 5000, 0, 2000, 0, 0, 0, 0, 0,  // 0xaa
};

const uint16_t kHoldMs[VPopPage::kCount] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x00
    0, 0, 0, 0, 0, 0, 2000, 0, 0, 0,  // 0x0a
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x14
    0, 0, 0, 2000, 0, 0, 0, 0, 0, 0,  // 0x1e
    0, 0, 0, 0, 0, 0, 0, 0, 2000, 0,  // 0x28
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x32
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x3c
    0, 0, 0, 0, 0, 0, 0, 0, 0, 2000,  // 0x46
    2000, 2000, 0, 0, 0, 0, 0, 0, 0, 2000,  // 0x50
    0, 2000, 0, 0, 2000, 2000, 2000, 0, 0, 0,  // 0x5a
    2000, 0, 0, 0, 0, 2000, 2000, 0, 0, 2000,  // 0x64
    2000, 0, 0, 0, 0, 0, 2000, 0, 0, 0,  // 0x6e
    0, 0, 0, 2000, 2000, 2000, 0, 0, 0, 0,  // 0x78
    0, 0, 0, 0, 0, 0, 0, 0, 0, 2000,  // 0x82
    0, 0, 0, 0, 0, 0, 0, 2000, 2000, 0,  // 0x8c
    2000, 0, 0, 0, 0, 2000, 2000, 2000, 0, 0,  // 0x96
    0, 0, 0, 0, 2000, 2000, 2000, 0, 0, 0,  // 0xa0
    0, 0, 0, 0, 0, 0, 0, 0, 2000, 0,  // 0xaa
};

// Table byte +0x19 (VA 0x00967a81 + id * 0x2c).
const uint8_t kBlocksKeys[VPopPage::kCount] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1,  // 0x00
    1, 1, 1, 1, 1, 1, 1, 0, 1, 1,  // 0x0a
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1,  // 0x14
    1, 0, 1, 0, 1, 1, 0, 0, 1, 1,  // 0x1e
    1, 1, 1, 1, 1, 1, 1, 0, 1, 0,  // 0x28
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x32
    1, 0, 1, 1, 1, 0, 1, 0, 1, 1,  // 0x3c
    1, 0, 1, 0, 1, 1, 1, 1, 1, 0,  // 0x46
    1, 1, 1, 1, 0, 0, 0, 0, 0, 0,  // 0x50
    0, 1, 0, 0, 1, 1, 0, 1, 1, 1,  // 0x5a
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x64
    1, 0, 0, 0, 1, 1, 0, 0, 1, 1,  // 0x6e
    1, 1, 1, 0, 0, 1, 1, 1, 1, 0,  // 0x78
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1,  // 0x82
    0, 1, 1, 0, 0, 1, 1, 0, 1, 1,  // 0x8c
    1, 0, 0, 1, 1, 1, 0, 1, 1, 1,  // 0x96
    1, 1, 1, 1, 1, 0, 0, 1, 0, 1,  // 0xa0
    1, 0, 1, 1, 0, 1, 0, 1, 0, 1,  // 0xaa
};

}  // namespace

bool PopPageBlocksKeys(uint32_t pop_id) {
    return pop_id < VPopPage::kCount && kBlocksKeys[pop_id] != 0;
}

// 0x00050ec8 VDisplayProxy::GetPopupKeyGroup
int PopupKeyGroup(int page, bool mirrorlink_shown) {
    switch (page) {
    case 1:
        return 0xd;
    case 2:
        return 6;
    case 3:
        return 1;
    case 4:
        return mirrorlink_shown ? 10 : 7;
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
        return 10;
    case 0xb:
        return 2;
    case 0xd:
        return 5;
    case 0x11:
        return 0xc;
    default:
        return 0;
    }
}

// 0x000518b0 VDisplayProxy::ReleasePopupHardKey (the checks; the caller
// releases the key)
bool PopupKeyPasses(const PopupKeyPassInput& in) {
    const int key = in.key;
    if (key == 3) {
        if (in.platform != 2) return false;
    } else if (key != 1 && key != 2 && key != 4 && key != 5) {
        return false;
    }
    if ((key == 1 && in.group != 0xd) || (key == 2 && in.group != 6) || (key == 4 && in.group != 2) ||
        (key == 5 && in.group != 7) || (key == 3 && in.group != 1)) {
        return false;
    }
    if (in.popup_blocks) return false;
    if (key == 1 && in.tuner_blocks) return false;
    if (in.page_1f_shown) return false;
    if (key == 5 && in.phone_page_shown) return false;
    if ((key == 4 || key == 2 || key == 5) && in.page_67_shown) return false;
    // RADIO only in audio modes 1 / 2, MEDIA only in 4..8 and 0x10.
    if (key == 1 && static_cast<uint8_t>(in.audio_mode - 1) >= 2) return false;
    if (key == 2 && static_cast<uint8_t>(in.audio_mode - 4) > 4 && in.audio_mode != 0x10) return false;
    return true;
}

uint32_t PopPageAutoCloseMs(uint32_t pop_id) {
    return pop_id < VPopPage::kCount ? kAutoCloseMs[pop_id] : 0;
}

uint32_t PopPageHoldMs(uint32_t pop_id) {
    return pop_id < VPopPage::kCount ? kHoldMs[pop_id] : 0;
}

void PopTimerStart(uint32_t pop_id, PopTimerSlot* slot) {
    const uint32_t hold = PopPageHoldMs(pop_id);
    slot->auto_ms = PopPageAutoCloseMs(pop_id);
    slot->hold_ms = hold != 0 ? hold + 1000 : 0;
    slot->pending = 0;
}

bool PopTimerTick(uint32_t pop_id, PopTimerSlot* slot) {
    bool hold_over = false;
    if (slot->hold_ms < 1000) {
        slot->hold_ms = 0;
        hold_over = true;
    } else {
        slot->hold_ms -= 1000;
        hold_over = slot->hold_ms == 0;
    }
    if (hold_over && slot->pending != 0 && PopPageHoldMs(pop_id) != 0) {
        return true;
    }
    if (slot->auto_ms < 1000) {
        slot->auto_ms = 0;
        if (PopPageAutoCloseMs(pop_id) != 0) {
            // TODO(phase3d): popup 0x6d also calls VPowerProxy 0x00056a00.
            slot->hold_ms = 0;
            return true;
        }
    } else {
        slot->auto_ms -= 1000;
    }
    return false;
}
