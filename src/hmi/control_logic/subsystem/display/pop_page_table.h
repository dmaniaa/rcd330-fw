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

// Table values; 0 for ids >= 0xb4 (PopPagePriority returns 0xff).
uint32_t PopPageAutoCloseMs(uint32_t pop_id);
uint32_t PopPageHoldMs(uint32_t pop_id);
uint8_t PopPagePriority(uint32_t pop_id);         // byte +0x04 of 0x00967a68
bool PopPageAllowNotReady(uint32_t pop_id);       // byte +0x05
bool PopPageDismissOnHigher(uint32_t pop_id);     // byte +0x08
bool PopPageWakeOnStandby(uint32_t pop_id);       // byte +0x09
bool PopPageTransparent(uint32_t pop_id);         // byte +0x1a (0x00967a82)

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
// closed now (hold_ms is 0 then, so ClosePage closes it). Sets *backlight_off
// when popup 0x6d auto-closes (0x00056a00).
bool PopTimerTick(uint32_t pop_id, PopTimerSlot* slot, bool* backlight_off = 0);

// 10-entry popup priority stack (VDisplayProxy +0x64, counts +0x54..+0x60,
// hidden LIFO history +0xcc).
enum { kPopStackSize = 10 };

struct PopStackEntry {
    int32_t pop_id;  // -1 when free
    int32_t state;   // 0 free, 1 shown, 2/3 pending, 4 hidden under higher-priority popup
};

struct PopStack {
    // Named `entries` (not `slots`) because Qt 4 defines `slots` as a macro.
    PopStackEntry entries[kPopStackSize];
    int32_t counts[4];
    int32_t hidden_history[kPopStackSize];
    int32_t hidden_count;
};

struct PopArbitrateResult {
    int32_t dismiss_pop_id;  // -1 if none; caller zeroes hold_ms and calls ClosePage
    int32_t hide_pop_id;     // -1 if none; already moved to state 4, caller closes screen
    bool inserted;           // false when all 10 slots are occupied
};

void PopStackInit(PopStack* stack);
// Stock 0x00053454: insert/update pop_id in state 1 and arbitrate against shown popups.
PopArbitrateResult PopStackArbitrateShow(PopStack* stack, uint32_t pop_id);
// Stock 0x00051828 / 0x00052a04 / 0x00053b98: remove pop_id from stack; returns restored
// hidden popup id (moved state 4 -> 1) or -1.
int32_t PopStackClose(PopStack* stack, uint32_t pop_id);
// Stock 0x00050ce0: first shown (state == 1) popup id, or 0xb4 when none.
uint8_t PopStackTop(const PopStack& stack);
// Current stack state (0=absent, 1=shown, 2/3=pending, 4=hidden) for pop_id.
int32_t PopStackState(const PopStack& stack, uint32_t pop_id);
// Stock 0x000512d0: true when any shown (1) or hidden (4) popup has wake_on_standby (+0x09).
bool PopStackHasActiveWake(const PopStack& stack);
// Stock 0x0005149c: true when no shown (1) popup is opaque (byte +0x1a == 0).
bool PopStackIsClear(const PopStack& stack);
// Stock 0x00051728: true when any shown (1) popup blocks hard keys (+0x19 != 0, excluding 10..14).
bool PopStackBlocksKeys(const PopStack& stack);

// Stock 0x00050ffc CheckPopupToShow portable decision logic.
struct PopCheckShowInput {
    uint8_t pop_id;
    int cur_display_page;
    uint8_t power_state;
    uint8_t hmi_run;
    uint8_t hmi_ready;
    int region_mode;
};
bool PopCheckShow(const PopCheckShowInput& in, bool* set_hmi_ready = 0);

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
