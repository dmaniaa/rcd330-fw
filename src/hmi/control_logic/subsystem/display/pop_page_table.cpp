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

// Table byte +0x04 (VA 0x00967a6c + id * 0x2c): priority (lower = higher).
const uint8_t kPriority[VPopPage::kCount] = {
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100,  // 0x00
    29, 29, 29, 29, 29, 100, 100, 29, 29, 29,  // 0x0a
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100,  // 0x14
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100,  // 0x1e
    100, 100, 90, 100, 100, 100, 100, 30, 100, 100,  // 0x28
    90, 90, 90, 90, 100, 100, 100, 100, 100, 100,  // 0x32
    100, 100, 100, 100, 100, 100, 100, 100, 90, 100,  // 0x3c
    100, 100, 100, 100, 100, 100, 100, 100, 90, 100,  // 0x46
    100, 100, 90, 100, 100, 100, 100, 100, 100, 100,  // 0x50
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100,  // 0x5a
    20, 60, 25, 100, 100, 20, 20, 35, 40, 40,  // 0x64
    100, 25, 25, 25, 100, 100, 50, 100, 100, 100,  // 0x6e
    99, 100, 100, 20, 20, 100, 100, 100, 100, 100,  // 0x78
    100, 100, 100, 100, 100, 100, 31, 31, 100, 100,  // 0x82
    100, 100, 100, 100, 100, 100, 100, 32, 100, 100,  // 0x8c
    100, 100, 100, 100, 100, 100, 100, 100, 100, 100,  // 0x96
    100, 100, 100, 100, 25, 100, 100, 100, 26, 29,  // 0xa0
    100, 100, 100, 100, 100, 100, 100, 28, 100, 100,  // 0xaa
};

// Table byte +0x05 (VA 0x00967a6d + id * 0x2c).
const uint8_t kAllowNotReady[VPopPage::kCount] = {
    0, 0, 0, 1, 1, 1, 1, 1, 1, 1,  // 0x00
    1, 1, 1, 1, 1, 0, 1, 1, 1, 1,  // 0x0a
    0, 0, 0, 1, 1, 1, 0, 0, 0, 0,  // 0x14
    0, 0, 0, 0, 0, 0, 0, 1, 1, 0,  // 0x1e
    0, 1, 1, 0, 0, 0, 0, 1, 1, 0,  // 0x28
    1, 1, 1, 1, 0, 0, 0, 1, 1, 1,  // 0x32
    0, 0, 0, 0, 0, 1, 0, 0, 1, 0,  // 0x3c
    0, 1, 0, 1, 0, 0, 0, 0, 1, 1,  // 0x46
    1, 1, 1, 0, 0, 0, 0, 1, 0, 0,  // 0x50
    1, 1, 0, 0, 1, 1, 0, 1, 1, 1,  // 0x5a
    1, 0, 1, 1, 1, 1, 1, 1, 1, 1,  // 0x64
    1, 0, 1, 0, 0, 1, 1, 0, 0, 0,  // 0x6e
    0, 1, 1, 0, 0, 1, 0, 0, 0, 0,  // 0x78
    0, 0, 0, 1, 0, 0, 1, 1, 1, 1,  // 0x82
    0, 0, 0, 1, 1, 0, 0, 1, 1, 1,  // 0x8c
    1, 1, 0, 1, 1, 0, 1, 1, 1, 1,  // 0x96
    1, 0, 1, 1, 1, 0, 0, 1, 0, 0,  // 0xa0
    1, 1, 1, 1, 1, 0, 0, 1, 1, 1,  // 0xaa
};

// Table byte +0x08 (VA 0x00967a70 + id * 0x2c): dismiss on higher/equal priority.
const uint8_t kDismissOnHigher[VPopPage::kCount] = {
    0, 0, 0, 1, 1, 1, 1, 1, 1, 1,  // 0x00
    0, 0, 0, 0, 0, 0, 1, 0, 0, 1,  // 0x0a
    0, 1, 1, 0, 0, 0, 1, 1, 1, 0,  // 0x14
    0, 0, 1, 0, 0, 0, 0, 0, 0, 0,  // 0x1e
    0, 0, 0, 0, 0, 0, 0, 0, 1, 0,  // 0x28
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x32
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x3c
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x46
    1, 1, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x50
    0, 1, 0, 0, 1, 1, 0, 1, 1, 1,  // 0x5a
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x64
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x6e
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x78
    0, 0, 0, 0, 0, 0, 1, 1, 1, 1,  // 0x82
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1,  // 0x8c
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x96
    1, 0, 0, 0, 1, 0, 0, 1, 0, 0,  // 0xa0
    1, 0, 1, 0, 0, 0, 0, 1, 0, 0,  // 0xaa
};

// Table byte +0x09 (VA 0x00967a71 + id * 0x2c): wake display on standby.
const uint8_t kWakeOnStandby[VPopPage::kCount] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 0,  // 0x00
    1, 1, 1, 1, 1, 0, 0, 1, 1, 1,  // 0x0a
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x14
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x1e
    0, 0, 1, 0, 0, 0, 0, 1, 0, 0,  // 0x28
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x32
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x3c
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x46
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x50
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x5a
    1, 0, 1, 0, 0, 1, 1, 1, 1, 1,  // 0x64
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x6e
    0, 1, 1, 0, 0, 0, 0, 0, 0, 0,  // 0x78
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x82
    0, 1, 0, 0, 0, 0, 0, 1, 0, 0,  // 0x8c
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x96
    0, 0, 1, 1, 0, 0, 0, 0, 0, 1,  // 0xa0
    0, 0, 0, 0, 0, 0, 0, 1, 0, 0,  // 0xaa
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

// Table byte +0x1a (VA 0x00967a82 + id * 0x2c): transparent to underlying touches.
const uint8_t kTransparent[VPopPage::kCount] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x00
    0, 0, 0, 0, 0, 0, 1, 0, 0, 0,  // 0x0a
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x14
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x1e
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x28
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x32
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x3c
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x46
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x50
    0, 0, 0, 0, 1, 1, 0, 1, 1, 1,  // 0x5a
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x64
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0x6e
    0, 1, 1, 0, 0, 0, 0, 0, 0, 0,  // 0x78
    0, 0, 0, 0, 0, 0, 1, 1, 0, 1,  // 0x82
    0, 1, 0, 0, 0, 0, 0, 0, 1, 0,  // 0x8c
    0, 0, 0, 1, 0, 0, 0, 0, 0, 0,  // 0x96
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 0xa0
    0, 0, 1, 0, 0, 0, 0, 0, 0, 1,  // 0xaa
};

void HiddenHistoryRemove(PopStack* stack, int32_t pop_id) {
    for (int i = 0; i < stack->hidden_count; ++i) {
        if (stack->hidden_history[i] == pop_id) {
            for (int j = i + 1; j < stack->hidden_count; ++j) {
                stack->hidden_history[j - 1] = stack->hidden_history[j];
            }
            --stack->hidden_count;
            return;
        }
    }
}

void HiddenHistoryPush(PopStack* stack, int32_t pop_id) {
    HiddenHistoryRemove(stack, pop_id);
    if (stack->hidden_count < kPopStackSize) {
        stack->hidden_history[stack->hidden_count++] = pop_id;
    }
}

void RecomputeCounts(PopStack* stack) {
    stack->counts[0] = 0;
    stack->counts[1] = 0;
    stack->counts[2] = 0;
    stack->counts[3] = 0;
    for (int i = 0; i < kPopStackSize; ++i) {
        const int32_t st = stack->entries[i].state;
        if (st >= 1 && st <= 4) {
            ++stack->counts[st - 1];
        } else {
            stack->entries[i].state = 0;
            stack->entries[i].pop_id = -1;
        }
    }
}

}  // namespace

uint8_t PopPagePriority(uint32_t pop_id) {
    return pop_id < VPopPage::kCount ? kPriority[pop_id] : 0xff;
}

bool PopPageAllowNotReady(uint32_t pop_id) {
    return pop_id < VPopPage::kCount && kAllowNotReady[pop_id] != 0;
}

bool PopPageDismissOnHigher(uint32_t pop_id) {
    return pop_id < VPopPage::kCount && kDismissOnHigher[pop_id] != 0;
}

bool PopPageWakeOnStandby(uint32_t pop_id) {
    return pop_id < VPopPage::kCount && kWakeOnStandby[pop_id] != 0;
}

bool PopPageTransparent(uint32_t pop_id) {
    return pop_id < VPopPage::kCount && kTransparent[pop_id] != 0;
}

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

bool PopTimerTick(uint32_t pop_id, PopTimerSlot* slot, bool* backlight_off) {
    if (backlight_off != 0) *backlight_off = false;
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
            if (pop_id == 0x6d && backlight_off != 0) {
                *backlight_off = true;
            }
            slot->hold_ms = 0;
            return true;
        }
    } else {
        slot->auto_ms -= 1000;
    }
    return false;
}

void PopStackInit(PopStack* stack) {
    for (int i = 0; i < kPopStackSize; ++i) {
        stack->entries[i].pop_id = -1;
        stack->entries[i].state = 0;
        stack->hidden_history[i] = -1;
    }
    stack->counts[0] = stack->counts[1] = stack->counts[2] = stack->counts[3] = 0;
    stack->hidden_count = 0;
}

// 0x00053454 PopStackArbitrateShow
// Portable 10-slot priority arbitration logic of VDisplayProxy.
PopArbitrateResult PopStackArbitrateShow(PopStack* stack, uint32_t pop_id) {
    PopArbitrateResult res;
    res.dismiss_pop_id = -1;
    res.hide_pop_id = -1;
    res.inserted = false;
    if (pop_id >= VPopPage::kCount) return res;

    // Check if pop_id is already in the stack or if a free slot exists.
    int existing_idx = -1;
    int free_idx = -1;
    for (int i = 0; i < kPopStackSize; ++i) {
        if (stack->entries[i].pop_id == static_cast<int32_t>(pop_id)) {
            existing_idx = i;
            break;
        }
        if (free_idx < 0 && stack->entries[i].state == 0) {
            free_idx = i;
        }
    }

    int32_t target_pop = -1;
    int target_idx = -1;
    bool target_dismiss = false;

    if (stack->counts[0] != 0) {
        int32_t top_pop = -1;
        int top_idx = -1;
        uint8_t top_prio = 0xff;
        for (int i = 0; i < kPopStackSize; ++i) {
            if (stack->entries[i].state == 1 && stack->entries[i].pop_id >= 0) {
                const uint8_t p = PopPagePriority(static_cast<uint32_t>(stack->entries[i].pop_id));
                if (p < top_prio) {
                    top_prio = p;
                    top_pop = stack->entries[i].pop_id;
                    top_idx = i;
                }
            }
        }
        if (top_pop != -1) {
            const uint8_t new_prio = PopPagePriority(pop_id);
            if (new_prio < top_prio) {
                // Stock 0x00053454 lines 44-45: higher-priority popup only
                // dismisses top_pop when dismiss_on_higher == 1; otherwise
                // top_pop stays in state 1 on its lower IGDT layer underneath.
                if (PopPageDismissOnHigher(static_cast<uint32_t>(top_pop))) {
                    target_pop = top_pop;
                    target_idx = top_idx;
                    target_dismiss = true;
                }
            } else if (new_prio == top_prio) {
                if (top_pop != static_cast<int32_t>(pop_id)) {
                    target_pop = top_pop;
                    target_idx = top_idx;
                    target_dismiss = PopPageDismissOnHigher(static_cast<uint32_t>(top_pop));
                }
            } else if (pop_id == 0x8d && top_prio == 100 &&
                       PopPageDismissOnHigher(static_cast<uint32_t>(top_pop))) {
                // STOCK-QUIRK: kPriority[0x8d] == 100, so new_prio > top_prio
                // can never be true when top_prio == 100 (stock 0x00053454 has
                // this unreachable branch verbatim).
                target_pop = top_pop;
                target_idx = top_idx;
                target_dismiss = true;
            } else {
                for (int i = 0; i < kPopStackSize; ++i) {
                    if (stack->entries[i].state == 1 && stack->entries[i].pop_id >= 0 &&
                        stack->entries[i].pop_id != static_cast<int32_t>(pop_id) &&
                        PopPagePriority(static_cast<uint32_t>(stack->entries[i].pop_id)) == new_prio) {
                        target_pop = stack->entries[i].pop_id;
                        target_idx = i;
                        target_dismiss = PopPageDismissOnHigher(static_cast<uint32_t>(target_pop));
                        break;
                    }
                }
            }
        }
    }

    // If all 10 slots are occupied and we are not replacing an existing entry or
    // dismissing one to free a slot, reject without mutating the stack.
    if (existing_idx < 0 && free_idx < 0 && !(target_pop != -1 && target_dismiss)) {
        return res;
    }

    if (target_pop != -1) {
        if (target_dismiss) {
            // Stock 0x00053454 marks the dismissed slot state 4 (without pushing
            // to hidden_history) so ClosePage(target_pop) cleans it up without
            // restoring an older hidden popup on top of pop_id.
            stack->entries[target_idx].state = 4;
            res.dismiss_pop_id = target_pop;
        } else {
            stack->entries[target_idx].state = 4;
            HiddenHistoryPush(stack, target_pop);
            res.hide_pop_id = target_pop;
        }
    }

    if (existing_idx >= 0) {
        stack->entries[existing_idx].state = 1;
        HiddenHistoryRemove(stack, static_cast<int32_t>(pop_id));
        res.inserted = true;
    } else if (free_idx >= 0) {
        stack->entries[free_idx].pop_id = static_cast<int32_t>(pop_id);
        stack->entries[free_idx].state = 1;
        res.inserted = true;
    } else if (target_idx >= 0 && target_dismiss) {
        // All 10 slots were full; evict the dismissed target slot so pop_id is
        // tracked immediately while the caller closes dismiss_pop_id.
        HiddenHistoryRemove(stack, target_pop);
        stack->entries[target_idx].pop_id = static_cast<int32_t>(pop_id);
        stack->entries[target_idx].state = 1;
        res.inserted = true;
    }

    RecomputeCounts(stack);
    return res;
}

// 0x00051828 PopStackClose
// Also covers 0x00052a04 hidden-history removal.
int32_t PopStackClose(PopStack* stack, uint32_t pop_id) {
    if (pop_id >= VPopPage::kCount) return -1;
    int idx = -1;
    for (int i = 0; i < kPopStackSize; ++i) {
        if (stack->entries[i].pop_id == static_cast<int32_t>(pop_id)) {
            idx = i;
            break;
        }
    }
    if (idx < 0) return -1;

    const int32_t old_state = stack->entries[idx].state;
    stack->entries[idx].state = 0;
    stack->entries[idx].pop_id = -1;
    HiddenHistoryRemove(stack, static_cast<int32_t>(pop_id));

    int32_t restore = -1;
    if (old_state == 1 && stack->hidden_count > 0) {
        uint8_t min_shown_prio = 0xff;
        for (int i = 0; i < kPopStackSize; ++i) {
            if (stack->entries[i].state == 1 && stack->entries[i].pop_id >= 0) {
                const uint8_t p = PopPagePriority(static_cast<uint32_t>(stack->entries[i].pop_id));
                if (p < min_shown_prio) min_shown_prio = p;
            }
        }
        const uint8_t closing_prio = PopPagePriority(pop_id);
        // Prefer most-recently-hidden popup of the same priority (stock 0x00051828),
        // provided no higher-priority popup is currently shown.
        for (int i = stack->hidden_count - 1; i >= 0; --i) {
            const int32_t cand = stack->hidden_history[i];
            if (cand >= 0) {
                const uint8_t p = PopPagePriority(static_cast<uint32_t>(cand));
                if (p == closing_prio && p <= min_shown_prio) {
                    restore = cand;
                    break;
                }
            }
        }
        // Otherwise restore the highest-priority (lowest prio value, most recent tie-break)
        // hidden popup with prio >= closing_prio and <= min_shown_prio.
        if (restore == -1) {
            uint8_t best_prio = 0xff;
            for (int i = stack->hidden_count - 1; i >= 0; --i) {
                const int32_t cand = stack->hidden_history[i];
                if (cand >= 0) {
                    const uint8_t p = PopPagePriority(static_cast<uint32_t>(cand));
                    if (p >= closing_prio && p <= min_shown_prio && p < best_prio) {
                        best_prio = p;
                        restore = cand;
                    }
                }
            }
        }
        if (restore != -1) {
            HiddenHistoryRemove(stack, restore);
            for (int i = 0; i < kPopStackSize; ++i) {
                if (stack->entries[i].pop_id == restore) {
                    stack->entries[i].state = 1;
                    break;
                }
            }
        }
    }

    RecomputeCounts(stack);
    return restore;
}

uint8_t PopStackTop(const PopStack& stack) {
    uint8_t best_id = VPopPage::kCount;
    uint8_t best_prio = 0xff;
    for (int i = 0; i < kPopStackSize; ++i) {
        if (stack.entries[i].state == 1 && stack.entries[i].pop_id >= 0 &&
            stack.entries[i].pop_id < VPopPage::kCount) {
            const uint8_t id = static_cast<uint8_t>(stack.entries[i].pop_id);
            const uint8_t prio = PopPagePriority(id);
            if (best_id == VPopPage::kCount || prio < best_prio) {
                best_id = id;
                best_prio = prio;
            }
        }
    }
    return best_id;
}

int32_t PopStackState(const PopStack& stack, uint32_t pop_id) {
    if (pop_id >= VPopPage::kCount) return 0;
    for (int i = 0; i < kPopStackSize; ++i) {
        if (stack.entries[i].pop_id == static_cast<int32_t>(pop_id)) {
            return stack.entries[i].state;
        }
    }
    return 0;
}

bool PopStackHasActiveWake(const PopStack& stack) {
    for (int i = 0; i < kPopStackSize; ++i) {
        const int32_t st = stack.entries[i].state;
        const int32_t id = stack.entries[i].pop_id;
        if ((st == 1 || st == 4) && id >= 0 && PopPageWakeOnStandby(static_cast<uint32_t>(id))) {
            return true;
        }
    }
    return false;
}

bool PopStackIsClear(const PopStack& stack) {
    for (int i = 0; i < kPopStackSize; ++i) {
        const int32_t id = stack.entries[i].pop_id;
        if (stack.entries[i].state == 1 && id >= 0 && !PopPageTransparent(static_cast<uint32_t>(id))) {
            return false;
        }
    }
    return true;
}

bool PopStackBlocksKeys(const PopStack& stack) {
    for (int i = 0; i < kPopStackSize; ++i) {
        const int32_t id = stack.entries[i].pop_id;
        if (stack.entries[i].state == 1 && id >= 0 && PopPageBlocksKeys(static_cast<uint32_t>(id)) &&
            (id < 10 || id > 14)) {
            return true;
        }
    }
    return false;
}

// 0x00050ffc PopCheckShow
bool PopCheckShow(const PopCheckShowInput& in, bool* set_hmi_ready) {
    if (set_hmi_ready != 0) *set_hmi_ready = false;
    if (in.pop_id >= VPopPage::kCount) return false;
    const bool run_state = (in.power_state == 3 || in.power_state == 6 || in.power_state == 0x0c);
    if (in.cur_display_page == 0x12 || !run_state) {
        return PopPageWakeOnStandby(in.pop_id) || in.hmi_run == 1;
    }
    if (in.hmi_ready == 0) {
        if (!PopPageWakeOnStandby(in.pop_id)) {
            if (in.region_mode == 2 && in.pop_id == 0xa8) {
                if (set_hmi_ready != 0) *set_hmi_ready = true;
                return true;
            }
            if (in.region_mode == 2 && in.pop_id == 0x70) {
                return true;
            }
            return false;
        }
        return true;
    }
    return true;
}
