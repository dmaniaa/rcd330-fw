// File name is ours; stock name unknown.
//
// Popup timing of VDisplayProxy (portable, host-tested): the per-popup
// auto-close and minimum-hold times of the stock popup table at
// VA 0x00967a68 (stride 0x2c: +0x0c auto-close ms, +0x10 hold ms) and the
// per-slot step of the 1 s popup tick (0x00054c50), the key-block column
// (+0x19) and the hard-key pass-through of the popup pages (0x000518b0).
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DISPLAY_POP_PAGE_TABLE_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DISPLAY_POP_PAGE_TABLE_H

#include <stdint.h>

namespace VPopPage {
enum { kCount = 0xb4 };
}

// Table values; 0 for ids >= 0xb4.
uint32_t PopPageAutoCloseMs(uint32_t pop_id);
uint32_t PopPageHoldMs(uint32_t pop_id);

// One shown popup slot: VDisplayProxy +0x18 (auto), +0x1c (hold), +0x20
// (close requested during the hold).
struct PopTimerSlot {
    uint32_t auto_ms;
    uint32_t hold_ms;
    uint8_t pending;
};

// ShowPopPage (0x00053d94): auto = table, hold = table + 1000 when non-zero.
void PopTimerStart(uint32_t pop_id, PopTimerSlot* slot);
// One 1 s step of 0x00054c50 for a shown popup. True when the popup must be
// closed now (hold_ms is 0 then, so ClosePage closes it).
bool PopTimerTick(uint32_t pop_id, PopTimerSlot* slot);

// Countdown in VDisplayProxy::PopupTimeOutTick (0x00054c50). Zero disarms it.
inline bool ScreenOffTick(int& seconds) {
    return seconds > 0 && --seconds == 0;
}

// Table byte +0x19: while such a popup is up, the hard keys a popup page
// hands back (0x00051728) are dropped. 0 for ids >= 0xb4.
bool PopPageBlocksKeys(uint32_t pop_id);

// 0x00050ec8: the hard-key group of logical page `page` (the current
// display page). Page 4 is 10 while a MirrorLink screen shows, else 7.
int PopupKeyGroup(int page, bool mirrorlink_shown);

// What VDisplayProxy 0x000518b0 checks before it hands a hard key a popup
// page did not use back to IGDT (hmi_wrapper_igdt_release_key).
struct PopupKeyPassInput {
    int key;              // VKeyDriver code
    int platform;         // VPowerProxy::GetPlatformType
    int group;            // PopupKeyGroup of the current display page
    uint8_t audio_mode;   // VAudioProxy::GetAudioMode
    bool popup_blocks;    // 0x00051728: a shown popup blocks keys
    bool tuner_blocks;    // 0x000517a8 (key 1 only): tuner page inactive or busy
    bool page_1f_shown;   // 0x00051894: screen 0x1f exists
    bool phone_page_shown;   // screen 0x7c, 4 or 2 exists (key 5)
    bool page_67_shown;      // screen 0x67 exists
};
// True when the key goes back to IGDT: RADIO (1), MEDIA (2), SETUP (4),
// PHONE (5), and VOICE (3) on platform 2, each only in its own group
// (0xd, 6, 2, 7, 1).
bool PopupKeyPasses(const PopupKeyPassInput& in);

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_DISPLAY_POP_PAGE_TABLE_H
