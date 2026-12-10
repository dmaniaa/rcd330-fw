// File name is ours; stock name unknown.
#include "display/page/media/media_popup_text.h"

#include <stddef.h>

namespace {

const uint32_t kStrPleaseWait = 0x167db;
const uint32_t kStrSdRemovable = 0x16552;
const uint32_t kStrUsbRemovable = 0x1668c;
const uint32_t kStrIpodRemovable = 0x16431;
const uint32_t kStrSdNotRemoved = 0x165e0;
const uint32_t kStrSdNotRemoved2 = 0x1666d;
const uint32_t kStrUsbNotRemoved = 0x1672e;
const uint32_t kStrIpodNotRemoved = 0x164a5;
const uint32_t kStrFunctionNotAvailable = 0xd4d8;
const uint32_t kStrDeviceNotAvailable = 0xd39e;
const uint32_t kStrNoPlayableFilesAvailable = 0xd37b;

const uint32_t kStrNoPlayableFiles = 0xd0b4;      // "%1: No playable files."
const uint32_t kStrNoPlayableFiles2 = 0xd142;     // its second line (empty in en_US)
const uint32_t kStrError = 0xd4aa;                // "Error: %1"
const uint32_t kStrNoPlayableAvailable = 0xd8cf;  // "No playable files available."
const uint32_t kStrNoPlayableAvailable2 = 0xd917;
const uint32_t kStrNotSupported = 0xd41f;         // "Device is not supported."
const uint32_t kStrHubNotSupported = 0x1d480;     // "USB hub is not supported."
const uint32_t kStrNotResponding = 0x1d51d;       // "Device is not responding."

const uint8_t kPopUnmountDone = 0x1d;
const uint8_t kPopUnmountFailed = 0x1e;
const uint8_t kPopUnmountWait = 0x21;
const uint8_t kPopFunctionNotAvailable = 0x16;
const uint8_t kPopDeviceNotAvailable = 0x15;

bool IsReleased(int state) {
    return state == 4 || state == 5;
}

PopupComText NoText(int count) {
    PopupComText t;
    t.count = count;
    t.line_id[0] = 0;
    t.line_id[1] = 0;
    t.utf8[0] = 0;
    t.utf8[1] = 0;
    t.utf8[2] = 0;
    t.bg_height = 0x5a;
    return t;
}

} // namespace

// The key tests of 0x00140358 / 0x0020540c / 0x002be87c / 0x00249c1c
// (common), 0x0015f920, 0x0015ee2c and 0x002bcce0.
bool MediaPopupKeyCloses(MediaPopupKeySet set, int key, int state, int platform) {
    if (!IsReleased(state)) return false;
    if (key == 1 || key == 2 || key == 5) return true;
    if (key == 4) return set != kPopupKeysSetupShort || state == 4;
    if (key == 10) return set == kPopupKeysVoiceApp || set == kPopupKeysApp;
    if (key == 3) return set == kPopupKeysVoiceApp || platform == 2;
    return false;
}

// The message switch of VPopupCom::InitDataToDynamicWare (0x001404c0) and
// its countdown twin 0x00142238. Both first reset the background to 0x5a
// and clear the six lines.
PopupComText PopupComMessageText(int message, int language, bool refresh) {
    PopupComText t = NoText(refresh ? 100 : 2);
    switch (message) {
    case 0:
        t.utf8[0] = "The media application is";
        t.utf8[1] = "currently not available";
        t.utf8[2] = "Please wait...";
        t.bg_height = 0xaa;
        break;
    case 1:
        t.utf8[0] = "An error occured. The media";
        t.utf8[1] = "application is not available.";
        t.bg_height = 0x82;
        break;
    case 2:
    case 3:
    case 4:
        t.line_id[0] = kStrPleaseWait;
        break;
    case 5:
        t.count = 5;
        t.line_id[0] = kStrSdRemovable;
        break;
    case 6:
        t.count = 5;
        t.line_id[0] = kStrUsbRemovable;
        break;
    case 7:
        t.count = 5;
        t.line_id[0] = kStrIpodRemovable;
        break;
    case 8:
        t.count = 5;
        t.line_id[0] = kStrSdNotRemoved;
        if (language == 2 || language == 3) {
            t.line_id[1] = kStrSdNotRemoved2;
            t.bg_height = 0x82;
        }
        break;
    case 9:
        t.count = 5;
        t.line_id[0] = kStrUsbNotRemoved;
        break;
    case 10:
        t.count = 5;
        t.line_id[0] = kStrIpodNotRemoved;
        break;
    case 0xb:
        t.utf8[0] = "Phone domain Error";
        break;
    case 0xc:
        t.utf8[0] = "Phone domain not available";
        break;
    case 0xd:
        t.utf8[0] = "During a phone call this source can";
        t.utf8[1] = "not be searched or activated.";
        t.bg_height = 0x82;
        break;
    case 0xe:
        t.line_id[0] = kStrFunctionNotAvailable;
        break;
    case 0xf:
        t.line_id[0] = kStrDeviceNotAvailable;
        break;
    case 0x10:
        t.count = 5;
        // STOCK-QUIRK: the countdown re-init sets no text (an empty bar).
        if (!refresh) t.line_id[0] = kStrNoPlayableFilesAvailable;
        break;
    default:
        break;
    }
    return t;
}

// 0x00142f08 VPopupCom::OnTimeOut (the part after the countdown)
PopupComTimeout PopupComOnTimeout(int message, bool sd_available, bool usb_available, bool ipod_available) {
    PopupComTimeout r = {0, 0, 0};
    bool available = false;
    int removed = 0;
    switch (message) {
    case 2:
        available = sd_available;
        removed = 5;
        break;
    case 3:
        available = usb_available;
        removed = 6;
        break;
    case 4:
        available = ipod_available;
        removed = 7;
        break;
    default:
        r.close_pop = PopupComPopForMessage(message);
        return r;
    }
    r.new_message = available ? removed + 3 : removed;
    r.show_pop = available ? kPopUnmountFailed : kPopUnmountDone;
    r.close_pop = kPopUnmountWait;
    return r;
}

uint8_t PopupComPopForMessage(int message) {
    switch (message) {
    case 5:
    case 6:
    case 7:
        return kPopUnmountDone;
    case 8:
    case 9:
    case 10:
        return kPopUnmountFailed;
    case 0xe:
        return kPopFunctionNotAvailable;
    case 0xf:
        return kPopDeviceNotAvailable;
    default:
        return 0;
    }
}

// 0x002054c4 VSystemMediaErrorPopupPage::InitDataToDynamicWare (the switch)
MediaErrorText MediaErrorPopupText(int code, int language) {
    MediaErrorText t;
    t.fmt = 0;
    t.arg = kStrPopupNoArg;
    t.fmt2 = 0;
    t.arg2 = kStrPopupNoArg;
    t.plain = 0;
    t.line2 = 0;
    t.bg_height = 0;
    t.ok_layout = false;
    t.tall_layout = false;
    const bool lang_0_to_4 = language >= 0 && language <= 4;
    switch (code) {
    case 1:
    case 3:
    case 5:
    case 7: {
        static const uint32_t kDevice[4] = {kStrPopupCd, kStrPopupUsb, kStrPopupSd, kStrPopupIpod};
        t.fmt = kStrError;
        t.arg = kDevice[code / 2];
        if (lang_0_to_4) t.bg_height = 0x5a;
        break;
    }
    case 2:
    case 4:
    case 6:
        t.fmt = kStrNoPlayableFiles;
        t.arg = code == 6 ? kStrPopupSd : (code == 4 ? kStrPopupUsb : kStrPopupCd);
        if (code == 2) {
            // STOCK-QUIRK: the CD text is overwritten with the USB one.
            t.fmt2 = kStrNoPlayableFiles;
            t.arg2 = kStrPopupUsb;
        }
        if (language == 3) {
            t.line2 = kStrNoPlayableFiles2;
            t.bg_height = 0x82;
        } else {
            t.bg_height = 0x5a;
        }
        break;
    case 8:
        t.fmt = kStrNoPlayableAvailable;
        t.arg = kStrPopupIpod;
        t.ok_layout = true;
        if (language == 2 || language == 3 || language == 4) {
            t.line2 = kStrNoPlayableAvailable2;
            t.tall_layout = true;
        }
        break;
    case 9:
    case 10:
    case 0xb:
    case 0xc:
        t.plain = kStrNotSupported;
        if (lang_0_to_4) t.bg_height = 0x5a;
        break;
    case 0xd:
        t.plain = kStrHubNotSupported;
        if (lang_0_to_4) t.bg_height = 0x5a;
        break;
    case 0xe:
        t.plain = kStrNotResponding;
        if (lang_0_to_4) t.bg_height = 0x5a;
        break;
    default:
        break;
    }
    return t;
}

uint32_t NoAudioFilesDeviceName(int code) {
    switch (code) {
    case 2:
        return kStrPopupCd;
    case 4:
        return kStrPopupUsb;
    case 6:
        return kStrPopupSd;
    case 8:
        return kStrPopupIpod;
    default:
        return 0;
    }
}

uint32_t LoadingPopupDeviceName(uint32_t mount_popup_device) {
    switch (mount_popup_device) {
    case 1:
        return kStrPopupUsb;
    case 2:
        return kStrPopupCd;
    case 3:
        return kStrPopupSd;
    case 4:
        return kStrPopupIpod;
    default:
        return 0;
    }
}

uint32_t ConfirmNoFilesDeviceName(int code) {
    switch (code) {
    case 1:
        return kStrPopupCd;
    case 3:
        return kStrPopupUsb;
    case 5:
        return kStrPopupSd;
    case 7:
        return kStrPopupIpod;
    default:
        return 0;
    }
}

// The play-mode switch of 0x002bce14 VComfirmMixRepeatSubfolder::OnBtnActiveClicked
MixRepeatReplay MixRepeatSubfolderReplay(uint32_t play_mode_button) {
    MixRepeatReplay r = {kReplayNone, 0};
    if (play_mode_button == 2) {
        r.cmd = kReplayShuffle;
        r.mode = 4;
    } else if (play_mode_button == 3) {
        r.cmd = kReplayRepeat;
        r.mode = 7;
    }
    return r;
}
