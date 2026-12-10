// Stock source: control_logic/mode/media/vmedianotifyfilter.cpp
#include "control_logic/mode/media/vmedianotifyfilter.h"

#include "control_logic/mode/ifilteractions.h"

namespace {

const char kFile[] = "control_logic/mode/media/vmedianotifyfilter.cpp";

const uint8_t kPopMount = 0x5f;       // mounting
const uint8_t kPopIpodError = 0x17;
const uint8_t kPopIpodFail = 0x18;
const uint8_t kPopNoSupport = 0x6e;   // error 3
const uint8_t kPopReadError = 0x95;   // error 2
const uint8_t kPopDeviceError = 0x96;
const uint8_t kScrCar = 10;
const int kRegionMode2 = 2;
const int kChannelNoMedia = 0x10;

enum { kDevCd = 0, kDevUsb = 1, kDevSd = 2, kDevIpod = 3 };

// Per opt/media device id: audio channel, mount popup device (0x000d8814),
// source code of the audio command filter and the previous media channels
// that let a region-2 No-Media source rebuild.
struct DeviceInfo {
    uint8_t channel;
    uint32_t popup_dev;
    uint8_t code;
    uint8_t prev_a;
    uint8_t prev_b;
};
const DeviceInfo kDevices[4] = {
    {3, 2, 3, 0, 0},  // CD: no region check
    {5, 1, 4, 5, 6},
    {7, 3, 5, 7, 7},
    {6, 4, 6, 6, 5},
};

bool IsPhoneMode(int mode) {
    return mode == 9 || mode == 0x0e || mode == 0x11;
}

FILTER_MSG SourceCmd(const FILTER_MSG& msg, uint8_t request, uint8_t code) {
    FILTER_MSG out = msg;
    out.valid = kFilterCmd;
    out.type = 2;
    out.para[0] = request;
    out.para[1] = code;
    return out;
}

}  // namespace

// 0x00045bdc VMediaNotifyFilter::VMediaNotifyFilter
VMediaNotifyFilter::VMediaNotifyFilter(IFilterActions* actions) : VBaseFilter(actions) {}

// Stock 0x00045314 (no decompile export).
VMediaNotifyFilter::~VMediaNotifyFilter() {}

// Stock 0x001afa10: any MirrorLink screen (0x54..0x57) is shown.
bool VMediaNotifyFilter::IsMirrorLinkShown() const {
    for (uint8_t scr = 0x54; scr <= 0x57; ++scr) {
        if (m_actions->IsScreenShown(scr)) return true;
    }
    return false;
}

// Name is ours: screen 10 is the current screen or under popups only.
bool VMediaNotifyFilter::IsCarPageUp() const {
    return m_actions->GetCurrentScreen() == kScrCar || m_actions->IsScreenInStack(kScrCar);
}

// Name is ours: the region branches repeated in 0x00044854.
bool VMediaNotifyFilter::SourceBuildAllowed(bool phone, int mode, uint8_t channel) const {
    const DeviceInfo* dev = 0;
    for (int i = 0; i < 4; ++i) {
        if (kDevices[i].channel == channel) dev = &kDevices[i];
    }
    if (dev == 0 || dev->code == 3) return true;  // CD builds in every region
    const int region = m_actions->GetRegionMode();
    if (region == 0 || region == 1) return true;
    if (region != kRegionMode2) return false;
    if (phone ? m_actions->GetSecondaryAudioChannel() != kChannelNoMedia : mode != kChannelNoMedia) return false;
    const int prev = m_actions->GetPrevAudioMode();
    return prev == dev->prev_a || prev == dev->prev_b;
}

// Name is ours: both 0x003472b4 session bytes read by the iPod paths are 0.
bool VMediaNotifyFilter::AppleSessionIdle() const {
    uint8_t a = 0;
    uint8_t b = 0;
    uint8_t c = 0;
    m_actions->GetAppleDeviceStatus(&a, &b, &c);
    return a == 0 && b == 0;
}

// 0x00044854 VMediaNotifyFilter::HandleMediaDevice
// Device ready (opt/media 0x16). When the mount popup waits for this device
// it closes and the device becomes the source ({1, code}, or {5, code} with
// the actual channel during a call / projection), unless App-Connect or
// MirrorLink owns the screen. The device's error flag is cleared.
FILTER_MSG VMediaNotifyFilter::HandleMediaDevice(const FILTER_MSG& msg) {
    const uint8_t device = msg.para[2];
    if (m_actions == 0 || device > kDevIpod) return msg;
    const DeviceInfo& info = kDevices[device];
    const int mode = m_actions->GetAudioMode();
    FilterLog(kFile, "HandleMediaDevice", 0xaa, " ==== HMI ==== INFO: VMediaProxy::CTRL_CMD_SOURCE_BUILD: %d %d ",
              device, mode);
    FILTER_MSG out = msg;
    if (mode == info.channel) {
        m_actions->SetMediaErrorType(device, 0);
        return out;
    }
    const bool phone = IsPhoneMode(mode);
    const bool waiting = m_actions->GetMountPopupDevice() == info.popup_dev;
    const bool mirrorlink = (mode == 0x0d || phone) && IsMirrorLinkShown();
    // STOCK-QUIRK: only the iPod path ignores the CarPlay / Android Auto
    // modes 0x0b / 0x0c here.
    const bool projection = mirrorlink || (device != kDevIpod && (mode == 0x0b || mode == 0x0c));
    bool ready = false;

    if (device == kDevSd && m_actions->GetRegionMode() == 1 && mode == 10 && waiting) {
        // STOCK-QUIRK: region 1 in audio mode 10 only reads the platform type.
        m_actions->SetMediaErrorType(device, 0);
        return out;
    }
    if (projection && waiting) {
        // The projection keeps the screen and the audio: popup only.
        ready = device != kDevIpod || AppleSessionIdle();
        if (device == kDevIpod && !ready) {
            m_actions->SetMediaErrorType(device, 0);
            return out;
        }
    } else if (!phone && waiting) {
        if (device == kDevIpod) {
            uint8_t a = 0;
            uint8_t b = 0;
            uint8_t c = 0;
            m_actions->GetAppleDeviceStatus(&a, &b, &c);
            if (a != 0 || b != 0 || m_actions->GetAppConnectSessionState() == 5 ||
                (m_actions->GetMediaDeviceFlags() & 0x08) == 0) {
                m_actions->SetMediaErrorType(device, 0);
                return out;
            }
        }
        if (SourceBuildAllowed(false, mode, info.channel)) {
            FilterLog(kFile, "HandleMediaDevice", 0xfc, " ==== HMI ==== INFO: VMediaProxy::CTRL_CMD_SOURCE_BUILD: ");
            out = SourceCmd(msg, 1, info.code);
        }
        ready = true;
    } else if (phone && waiting) {
        if (device == kDevIpod && !AppleSessionIdle()) {
            m_actions->SetMediaErrorType(device, 0);
            return out;
        }
        if (SourceBuildAllowed(true, mode, info.channel)) {
            m_actions->SetActualAudioChannel(info.channel);
            out = SourceCmd(msg, 5, info.code);
        }
        ready = true;
    }
    if (ready) {
        m_actions->SetMediaDeviceReady(device);
        m_actions->ClosePopPage(kPopMount);
        m_actions->SetMountPopupDevice(0);
    }
    m_actions->SetMediaErrorType(device, 0);
    return out;
}

// Stock 0x0004535c (no decompile export): VMediaNotifyFilter::HandleMediaError.
// Error report (opt/media 0x1a, para[3] error type): error popup and code,
// the mount popup closes, and a failing current source is removed ({4, code}).
FILTER_MSG VMediaNotifyFilter::HandleMediaError(const FILTER_MSG& msg) {
    const uint8_t device = msg.para[2];
    const uint8_t error = msg.para[3];
    if (m_actions == 0 || device > kDevIpod) return msg;
    const DeviceInfo& info = kDevices[device];
    const int mode = m_actions->GetAudioMode();
    // On the car page of platform 2 only "read error" (2) pops up.
    const bool quiet = m_actions->GetPlatformType() == 2 && IsCarPageUp() && error != 2 &&
                       m_actions->GetCarPageFlag() != 0;
    if (!quiet && error != 0) {
        bool show = true;
        if (device == kDevIpod) {
            const int region = m_actions->GetRegionMode();
            if ((region == 1 || region == kRegionMode2)) {
                uint8_t a = 0;
                uint8_t b = 0;
                uint8_t c = 0;
                m_actions->GetAppleDeviceStatus(&a, &b, &c);
                if (a == 1 || b == 1) {
                    FilterLog(kFile, "HandleMediaError", 0, " ==== HMI ==== INFO: MEDIA_DEVICE_IPOD NO SUPPORT");
                    show = false;
                }
            }
        }
        if (show) {
            // Error codes (0x000d8624): 3 -> 2 + 2*dev, other -> 1 + 2*dev,
            // 2 -> 9 + dev.
            uint8_t pop = 0;
            uint8_t code = 0;
            if (error == 3) {
                pop = device == kDevIpod ? kPopIpodError : kPopNoSupport;
                code = static_cast<uint8_t>(2 + 2 * device);
            } else if (error == 2) {
                pop = kPopReadError;
                code = static_cast<uint8_t>(9 + device);
            } else {
                pop = device == kDevIpod ? kPopIpodFail : kPopDeviceError;
                code = static_cast<uint8_t>(1 + 2 * device);
            }
            m_actions->ShowPopPage(pop);
            m_actions->SetMediaErrorCode(code);
            if (m_actions->GetMountPopupDevice() == info.popup_dev) {
                m_actions->ClosePopPage(kPopMount);
                m_actions->SetMountPopupDevice(0);
            }
        }
    }
    if (mode == info.channel && error != 0) {
        return SourceCmd(msg, 4, info.code);
    }
    return msg;
}

// 0x000445f8 VMediaNotifyFilter::HandleMediaReDevice
// Device removed (opt/media 0x17): the mount popup of the device goes, its
// error flag is cleared and, unless No-Media plays, its source is removed
// ({4, code}).
FILTER_MSG VMediaNotifyFilter::HandleMediaReDevice(const FILTER_MSG& msg) {
    const uint8_t device = msg.para[2];
    if (m_actions == 0 || device > kDevIpod) return msg;
    const DeviceInfo& info = kDevices[device];
    // DEVIATION: stock VMediaProxy::RecieveVmfMsg (0x000d9360, item 0x17)
    // force-closes the iPod error popup 0x17 for devices 1 and 3 on the VMF
    // thread; ours does it here on the control thread, before the filter.
    if ((device == kDevUsb || device == kDevIpod) && m_actions->GetPopPageState(kPopIpodError) == 1) {
        m_actions->ForceClosePopPage(kPopIpodError);
    }
    // The iPod does not check the mounting device.
    if ((device == kDevIpod || m_actions->GetMountDevice() == device) &&
        m_actions->GetMountPopupDevice() == info.popup_dev) {
        m_actions->SetMountPopupDevice(0);
        m_actions->ForceClosePopPage(kPopMount);
    }
    FILTER_MSG out = msg;
    if (m_actions->GetAudioMode() != kChannelNoMedia) {
        out = SourceCmd(msg, 4, info.code);
    }
    m_actions->SetMediaErrorType(device, 0);
    return out;
}

// 0x0004432c VMediaNotifyFilter::HandleMediaMount
// Mount state (opt/media 0x1b, para[3] 1 = mounting): the mount popup 0x5f
// for a device that does not play yet; a failed mount closes it again. The
// notification is consumed (stock returns a zeroed message).
FILTER_MSG VMediaNotifyFilter::HandleMediaMount(const FILTER_MSG& msg) {
    FILTER_MSG out;
    out.Reset();
    const uint8_t device = msg.para[2];
    if (m_actions == 0) return out;
    const int mode = m_actions->GetAudioMode();
    const int car_flag = m_actions->IsScreenShown(kScrCar) ? m_actions->GetCarPageFlag() : 0;
    if (msg.para[3] != 1) {
        if (device <= kDevIpod && m_actions->GetMountPopupDevice() == kDevices[device].popup_dev) {
            m_actions->ClosePopPage(kPopMount);
        }
        return out;
    }
    if (device <= kDevIpod && mode == kDevices[device].channel) return out;
    const int power = m_actions->GetPowerState();
    if (power == 3 || power == 6 || m_actions->GetRemoteWakeFlag()) {
        bool popup_path = true;
        if (car_flag != 0 && m_actions->GetRegionMode() != kRegionMode2 && IsCarPageUp()) {
            popup_path = false;
            if (m_actions->GetCarPageState() == 3) m_actions->ShowPopPage(kPopMount);
        }
        if (popup_path) {
            uint8_t a = 0;
            uint8_t b = 0;
            uint8_t c = 0;
            m_actions->GetAppleDeviceStatus(&a, &b, &c);
            if (!(b == 1 || a == 1) || device != kDevIpod) m_actions->ShowPopPage(kPopMount);
        }
        m_actions->UpdateBacklight();
    }
    if (device <= kDevIpod) m_actions->SetMountPopupDevice(kDevices[device].popup_dev);
    return out;
}
