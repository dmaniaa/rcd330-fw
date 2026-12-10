// Stock source: display/page/system_setup/vsystemmedia_error_popuppage.cpp
#include "display/page/system_setup/vsystemmedia_error_popuppage.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const char kFile[] = "display/page/system_setup/vsystemmedia_error_popuppage.cpp";
const uint8_t kScreen = 0x51;
const uint8_t kScrSdDeviceError = 0xcb;
const uint8_t kScrUsbDeviceError = 0xcc;
const uint8_t kStartTicks = 200;
// Popups of screen 0x51.
const uint8_t kPopIpodError = 0x17;
const uint8_t kPopDiscLoading = 0x61;
const uint8_t kPopUsbError = 0x62;
const uint8_t kPopDeviceError99 = 99;
const uint8_t kPopReadError = 0x95;
const uint8_t kPopDeviceError = 0x96;
const uint8_t kCodeIpodNoFiles = 8;
const unsigned kLineTextIds[6] = {0x45d, 0x45e, 0x45f, 0x460, 0x461, 0x462};
const char* const kLineNames[6] = {
    "m_Textline1", "m_Textline2", "m_Textline3", "m_Textline4", "m_Textline5", "m_Textline6",
};
const int kLineLogLines[6] = {0x1f2, 0x1f6, 0x1fa, 0x1fe, 0x202, 0x206};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

} // namespace

// 0x0020540c VSystemMediaErrorPopupPage::IgdtKeyHandler
// Name is ours.
unsigned VSystemMediaErrorPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kPopDiscLoading);
        display->ForceClosePage(kPopDeviceError99);
        display->ForceClosePage(kPopUsbError);
        display->ForceClosePage(kPopDeviceError);
        display->ForceClosePage(kPopIpodError);
        display->ForceClosePage(kPopReadError);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0020635c VSystemMediaErrorPopupPage::VSystemMediaErrorPopupPage
VSystemMediaErrorPopupPage::VSystemMediaErrorPopupPage()
    : m_ticks(0), m_background(0), m_background_second(0), m_backgroundline(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40101578, 0, 0, 800, 0x82, 3);
    if (!m_background) {
        LogNull("m_background", "VSystemMediaErrorPopupPage", 0x1c5);
    } else {
        m_background->SetSize(800, 0x5a);
    }
    m_background_second = ControlCreator::CreateComposite(this, kScreen, 0x40101579, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010157a, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x4010157b, 0x47, 0x39, 0x292, 0x45, 1);
    if (!m_background_second) {
        LogNull("m_background_second", "VSystemMediaErrorPopupPage", 0x1d2);
    } else {
        m_background_second->SetSize(800, 0xbc);
        m_background_second->SetVisibility(false);
    }
    if (!m_backgroundline) {
        LogNull("m_backgroundline", "VSystemMediaErrorPopupPage", 0x1d7);
    } else {
        m_backgroundline->SetY(0x3c);
        m_backgroundline->SetVisibility(false);
    }
    if (!m_btnOK) {
        LogNull("m_btnOK", "VSystemMediaErrorPopupPage", 0x1dc);
    } else {
        m_btnOK->SetY(0x39);
        m_btnOK->SetVisibility(false);
        m_btnOK->SetText(0, kStrPopupOk);
        IgdtTextItem* text = m_btnOK->GetTextItem(0);
        if (!text) {
            LogNull("pTempTxt", "VSystemMediaErrorPopupPage", 0x1e2);
        } else {
            text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnCancelClicked(Item*, int32_t, int32_t, int32_t)));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
    }
    for (int i = 0; i < 6; ++i) {
        if (!m_lines[i]) {
            LogNull(kLineNames[i], "VSystemMediaErrorPopupPage", kLineLogLines[i]);
            continue;
        }
        m_lines[i]->SetText("", 0);
    }
    for (int i = 0; i < 6; ++i) {
        AddChild(m_lines[i]);
    }
}

// 0x00206c84 VSystemMediaErrorPopupPage::~VSystemMediaErrorPopupPage
VSystemMediaErrorPopupPage::~VSystemMediaErrorPopupPage() {}

// 0x00206d08 VSystemMediaErrorPopupPage::Start
void VSystemMediaErrorPopupPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
    m_ticks = kStartTicks;
}

// 0x00206d38 VSystemMediaErrorPopupPage::Stop
// The iPod OK layout (code 8) leaves the iPod error code.
void VSystemMediaErrorPopupPage::Stop() {
    VMediaProxy* media = VMediaProxy::Instance();
    if (media->GetErrorFlag() != 0) media->SetErrorCode(media->GetErrorCodeIpod());
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00206d98 VSystemMediaErrorPopupPage::TouchScreenHandler
// A release closes the popups; with the iPod OK layout a touch on the OK
// button is left to the button.
void VSystemMediaErrorPopupPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (VMediaProxy::Instance()->GetErrorCode() != kCodeIpodNoFiles) {
        if (type != 5 || !IsActive()) return;
        display->ForceClosePage(kPopDiscLoading);
        display->ForceClosePage(kPopDeviceError99);
        display->ForceClosePage(kPopUsbError);
        display->ForceClosePage(kPopDeviceError);
        display->ForceClosePage(kPopReadError);
        return;
    }
    const int32_t bx = m_btnOK->GetAbsX();
    const int32_t by = m_btnOK->GetAbsY();
    if (x <= bx + m_btnOK->GetWidth() && y <= by + m_btnOK->GetHeight() && bx <= x && by <= y) return;
    if (type != 5 || !IsActive()) return;
    display->ForceClosePage(kPopIpodError);
}

// Stock 0x00206d8c (no decompile export): empty.
void VSystemMediaErrorPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x00206ee0 VSystemMediaErrorPopupPage::UpdateHeadlineDisplay
// STOCK-QUIRK: popups 0x17 and 0x95 are left to their own timers.
void VSystemMediaErrorPopupPage::UpdateHeadlineDisplay() {
    if (--m_ticks != 0) return;
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ClosePage(kPopDiscLoading);
    display->ClosePage(kPopDeviceError99);
    display->ClosePage(kPopUsbError);
    display->ClosePage(kPopDeviceError);
}

// 0x00206f30 VSystemMediaErrorPopupPage::OnCancelClicked
void VSystemMediaErrorPopupPage::OnCancelClicked(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->ClosePage(kPopIpodError);
    VMediaProxy::Instance()->SetErrorFlag(0);
}

// 0x002054c4 VSystemMediaErrorPopupPage::InitDataToDynamicWare
void VSystemMediaErrorPopupPage::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        m_lines[i]->SetText("", 0);
    }
    if (!m_btnOK) {
        LogNull("m_btnOK", "InitDataToDynamicWare", 0x89);
    } else {
        m_btnOK->SetVisibility(false);
    }
    if (!m_backgroundline) {
        LogNull("m_backgroundline", "InitDataToDynamicWare", 0x8d);
    } else {
        m_backgroundline->SetVisibility(false);
    }
    if (!m_background) {
        LogNull("m_background", "InitDataToDynamicWare", 0x91);
    } else {
        m_background->SetVisibility(true);
        m_background->SetSize(800, 0x5a);
    }
    if (!m_background_second) {
        LogNull("m_background_second", "InitDataToDynamicWare", 0x96);
    } else {
        m_background_second->SetVisibility(false);
    }

    VMediaProxy* media = VMediaProxy::Instance();
    const MediaErrorText t = MediaErrorPopupText(media->GetErrorCode(), VDisplayProxy::Instance()->GetLanguage());
    if (t.ok_layout) {
        if (m_background) m_background->SetVisibility(false);
        if (m_btnOK) m_btnOK->SetVisibility(true);
        if (m_backgroundline) m_backgroundline->SetVisibility(true);
        if (m_background_second) m_background_second->SetVisibility(true);
    }
    if (t.fmt != 0) m_lines[0]->SetTextArgIds(t.fmt, t.arg, kIgdtNoArg, kIgdtNoArg);
    if (t.fmt2 != 0) m_lines[0]->SetTextArgIds(t.fmt2, t.arg2, kIgdtNoArg, kIgdtNoArg);
    if (t.plain != 0) m_lines[0]->SetText(t.plain);
    if (t.line2 != 0) m_lines[1]->SetText(t.line2);
    if (t.tall_layout) {
        if (m_background_second) m_background_second->SetSize(800, 0xe4);
        if (m_btnOK) m_btnOK->SetY(0x61);
        if (m_backgroundline) m_backgroundline->SetY(100);
    }
    if (t.bg_height != 0 && m_background) m_background->SetSize(800, t.bg_height);
    if (t.ok_layout) media->SetErrorFlag(1);
    media->SetErrorCode(media->GetErrorCode());
}

// 0x00160be4 VSystemMediaCDDeviceErrorPopupPage::VSystemMediaCDDeviceErrorPopupPage
VSystemMediaCDDeviceErrorPopupPage::VSystemMediaCDDeviceErrorPopupPage() {}

// Stock 0x00160b00 (no decompile export): empty.
void VSystemMediaCDDeviceErrorPopupPage::Start() {}

// Stock 0x00160b04 (no decompile export): empty.
void VSystemMediaCDDeviceErrorPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// Stock 0x00160bdc (no decompile export).
unsigned VSystemMediaCDDeviceErrorPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00160e94 VSystemMediaSDDeviceErrorPopupPage::VSystemMediaSDDeviceErrorPopupPage
VSystemMediaSDDeviceErrorPopupPage::VSystemMediaSDDeviceErrorPopupPage() {}

// 0x00160dcc VSystemMediaSDDeviceErrorPopupPage::Start
void VSystemMediaSDDeviceErrorPopupPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScrSdDeviceError, 0, this);
}

// Stock 0x00160db4 (no decompile export).
void VSystemMediaSDDeviceErrorPopupPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScrSdDeviceError, 0);
}

// Stock 0x00160da8 (no decompile export): touches are ignored.
void VSystemMediaSDDeviceErrorPopupPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    (void)type;
}

// Stock 0x00160d9c (no decompile export): empty.
void VSystemMediaSDDeviceErrorPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// Stock 0x00160e8c (no decompile export).
unsigned VSystemMediaSDDeviceErrorPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00160d38 VSystemMediaUSBDeviceErrorPopupPage::VSystemMediaUSBDeviceErrorPopupPage
VSystemMediaUSBDeviceErrorPopupPage::VSystemMediaUSBDeviceErrorPopupPage() {}

// 0x00160c70 VSystemMediaUSBDeviceErrorPopupPage::Start
void VSystemMediaUSBDeviceErrorPopupPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScrUsbDeviceError, 0, this);
}

// Stock 0x00160c58 (no decompile export).
void VSystemMediaUSBDeviceErrorPopupPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScrUsbDeviceError, 0);
}

// Stock 0x00160c4c (no decompile export): touches are ignored.
void VSystemMediaUSBDeviceErrorPopupPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    (void)type;
}

// Stock 0x00160c40 (no decompile export): empty.
void VSystemMediaUSBDeviceErrorPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// Stock 0x00160d30 (no decompile export).
unsigned VSystemMediaUSBDeviceErrorPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}
