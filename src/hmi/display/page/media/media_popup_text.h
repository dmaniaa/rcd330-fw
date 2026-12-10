// File name is ours; stock name unknown.
//
// Portable (no Qt) decisions of the media popup pages, so the host tests can
// pin them: the hard keys each popup key handler closes its popup on, the
// message texts of VPopupCom (screen 0x00) and its 1 s countdown, and the
// error-code texts of the media error (0x51), no-audio-files (0xca), loading
// (0xc9) and "no files" confirm (0x77) popups. The pages apply them.
//
// String ids are the stock compressed-string ids; language is
// VDisplayProxy::GetLanguage (0x00050ad0).
#ifndef RCD330_HMI_DISPLAY_PAGE_MEDIA_MEDIA_POPUP_TEXT_H
#define RCD330_HMI_DISPLAY_PAGE_MEDIA_MEDIA_POPUP_TEXT_H

#include <stdint.h>

// Device names shared by the %1 texts.
enum {
    kStrPopupCd = 0xd9af,    // "CD"
    kStrPopupSd = 0xd9b8,    // "SD card"
    kStrPopupUsb = 0xe4,     // "USB"
    kStrPopupIpod = 0xdf,    // "iPod"
    kStrPopupOk = 0xd8c0,    // "OK" (0x51 / 0xca button)
    kStrPopupNoArg = 0xffffffffu,
};

// Which hard keys a popup's IGDT key handler closes the popup on (keys are
// VKeyDriver codes, state 4 / 5 the short / long release). Every set closes
// on RADIO (1), MEDIA (2), SETUP (4) and PHONE (5) released, and on VOICE
// (3) released on platform 2.
enum MediaPopupKeySet {
    kPopupKeysCommon = 0,      // 0x00, 0x51, 0x77, 0x7f
    kPopupKeysVoiceApp = 1,    // 0xca (0x0015f920): also VOICE and APP (10)
    kPopupKeysApp = 2,         // 0xc9 (0x0015ee2c): also APP
    kPopupKeysSetupShort = 3,  // 0xb5 (0x002bcce0): SETUP on the short release only
};
bool MediaPopupKeyCloses(MediaPopupKeySet set, int key, int state, int platform);

// What VPopupCom shows for PageManager message `message` (+0x68). refresh:
// the countdown re-init (0x00142238, count 100) instead of the Start one
// (InitDataToDynamicWare 0x001404c0, count 2). Lines without a string id
// (0) carry utf8 text (NULL for none); bg_height is the m_background height.
struct PopupComText {
    int count;            // +0x70: seconds until OnTimeOut acts
    uint32_t line_id[2];  // m_Textline1 / 2 string ids, 0 = none
    const char* utf8[3];  // m_Textline1..3 engineering texts, NULL = none
    int bg_height;        // 0x5a, 0x82 or 0xaa
};
PopupComText PopupComMessageText(int message, int language, bool refresh);

// VPopupCom::OnTimeOut (0x00142f08) once the countdown ends: the message
// (PageManager +0xfc) decides. Unmount waits 2 / 3 / 4 (SD, USB, iPod)
// turn into "can be removed" (5..7, popup 0x1d) or "not removed safely"
// (8..10, popup 0x1e) as the device went away or not, then close popup
// 0x21; the other messages close their own popup.
struct PopupComTimeout {
    int new_message;   // stored to PageManager +0xfc and re-shown; 0 = none
    uint8_t show_pop;  // ShowPopPage, 0 = none
    uint8_t close_pop; // ClosePage, 0 = none
};
PopupComTimeout PopupComOnTimeout(int message, bool sd_available, bool usb_available, bool ipod_available);
// The popup VPopupCom's touch release / key handler force-closes for a
// message (0x00142194 / 0x00140358), 0 for none.
uint8_t PopupComPopForMessage(int message);

// VSystemMediaErrorPopupPage::InitDataToDynamicWare (0x002054c4) for media
// error code `code` (VMediaProxy +0x23).
struct MediaErrorText {
    uint32_t fmt;          // m_Textline1 format id (with %1 = arg), 0 = plain id below
    uint32_t arg;          // %1 string id
    uint32_t fmt2, arg2;   // a second SetText on m_Textline1 (STOCK-QUIRK of code 2), 0 = none
    uint32_t plain;        // m_Textline1 plain string id, 0 = none
    uint32_t line2;        // m_Textline2 string id, 0 = none
    int bg_height;         // m_background height, 0 = unchanged
    bool ok_layout;        // code 8: background hidden, OK button / line / second background shown
    bool tall_layout;      // code 8 in languages 2..4: second background 0xe4 high, button at 0x61
};
MediaErrorText MediaErrorPopupText(int code, int language);

// VSystemMediaNoAudioFilesPopupPage::InitDataToDynamicWare (0x0015f9b4):
// codes 2 / 4 / 6 / 8 (CD, USB, SD, iPod) show "%1: No playable files."
// (arg = the device); 0 for the other codes (nothing shown).
uint32_t NoAudioFilesDeviceName(int code);

// VSystemMediaLoadingPopupPage 0x0015eeac: the "Loading %1..." device for
// the mount popup device (VMediaProxy +0x2084: 1 USB, 2 CD, 3 SD, 4 iPod),
// 0 for any other value (plain "Loading..." and the popup closes).
uint32_t LoadingPopupDeviceName(uint32_t mount_popup_device);

// VConfirmMediaRcpErrorNoFiles::InitDataToDynamicWare (0x002be938): the
// "Error: %1" device for codes 1 / 3 / 5 / 7, 0 for the others.
uint32_t ConfirmNoFilesDeviceName(int code);

// What VComfirmMixRepeatSubfolder::OnBtnActiveClicked (0x002bce14) replays
// for VMediaProxy's play-mode button: Mix (2) -> OnBrowseReqShuffle(dev, 4),
// Repeat (3) -> OnBrowseReqRepeat(dev, 7), anything else nothing.
enum MixRepeatReplayCmd { kReplayNone, kReplayShuffle, kReplayRepeat };
struct MixRepeatReplay {
    MixRepeatReplayCmd cmd;
    uint8_t mode;  // the request's mode byte (with subfolders)
};
MixRepeatReplay MixRepeatSubfolderReplay(uint32_t play_mode_button);

#endif // RCD330_HMI_DISPLAY_PAGE_MEDIA_MEDIA_POPUP_TEXT_H
