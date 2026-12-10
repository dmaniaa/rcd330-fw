// Stock source: display/page/system_setup/vsystemmedianoaudiofilespopuppage.cpp
#include "display/page/system_setup/vsystemmedianoaudiofilespopuppage.h"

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

const char kFile[] = "display/page/system_setup/vsystemmedianoaudiofilespopuppage.cpp";
const uint8_t kScreen = 0xca;
const uint8_t kPopNoAudioFiles = 0x6e;
const uint32_t kStrNoPlayableFiles = 0xd0b4;   // "%1: No playable files."
const uint32_t kStrNoPlayableFiles2 = 0xd142;  // its second line (empty in en_US)
const int kLanguageChinese = 3;

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

} // namespace

// 0x0015f920 VSystemMediaNoAudioFilesPopupPage::IgdtKeyHandler
// Name is ours.
unsigned VSystemMediaNoAudioFilesPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysVoiceApp, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kPopNoAudioFiles);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0016056c VSystemMediaNoAudioFilesPopupPage::VSystemMediaNoAudioFilesPopupPage
VSystemMediaNoAudioFilesPopupPage::VSystemMediaNoAudioFilesPopupPage()
    : m_background(0), m_background_second(0), m_backgroundline(0), m_btnOK(0), m_Textline1(0), m_Textline2(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102526, 0, -3, 800, 0x5a, 3);
    m_background_second = ControlCreator::CreateComposite(this, kScreen, 0x40102527, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102528, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x40102529, 0x47, 0x39, 0x292, 0x45, 1);
    if (!m_background_second) {
        LogNull("m_background_second", "VSystemMediaNoAudioFilesPopupPage", 0x16f);
    } else {
        m_background_second->SetSize(800, 0xbc);
        m_background_second->SetVisibility(false);
    }
    if (!m_backgroundline) {
        LogNull("m_backgroundline", "VSystemMediaNoAudioFilesPopupPage", 0x175);
    } else {
        m_backgroundline->SetY(0x3c);
        m_backgroundline->SetVisibility(false);
    }
    if (!m_btnOK) {
        LogNull("m_btnOK", "VSystemMediaNoAudioFilesPopupPage", 0x17a);
    } else {
        m_btnOK->SetY(0x39);
        m_btnOK->SetVisibility(false);
        m_btnOK->SetText(0, kStrPopupOk);
        IgdtTextItem* text = m_btnOK->GetTextItem(0);
        if (!text) {
            LogNull("pTempTxt", "VSystemMediaNoAudioFilesPopupPage", 0x180);
        } else {
            text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
    }
    m_Textline1 = new IgdtTextItem(0x9e8);
    m_Textline1->SetText("", 0);
    AddChild(m_Textline1);
    m_Textline2 = new IgdtTextItem(0x9e9);
    m_Textline2->SetText("", 0);
    AddChild(m_Textline2);
}

// 0x0015f838 VSystemMediaNoAudioFilesPopupPage::~VSystemMediaNoAudioFilesPopupPage
VSystemMediaNoAudioFilesPopupPage::~VSystemMediaNoAudioFilesPopupPage() {}

// 0x00160544 VSystemMediaNoAudioFilesPopupPage::Start
void VSystemMediaNoAudioFilesPopupPage::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// 0x0015f7d4 VSystemMediaNoAudioFilesPopupPage::Stop
// The iPod OK layout of the media error popup leaves the iPod error code.
void VSystemMediaNoAudioFilesPopupPage::Stop() {
    VMediaProxy* media = VMediaProxy::Instance();
    if (media->GetErrorFlag() != 0) media->SetErrorCode(media->GetErrorCodeIpod());
    VBasePage::Stop();
    VDisplayProxy::Instance()->ClearPopupRects();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0015f8c8 VSystemMediaNoAudioFilesPopupPage::TouchScreenHandler
void VSystemMediaNoAudioFilesPopupPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    if (type != 5 || !IsActive()) return;
    VDisplayProxy::Instance()->ForceClosePage(kPopNoAudioFiles);
}

// Stock 0x0015f7c8 (no decompile export): empty.
void VSystemMediaNoAudioFilesPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x0015f9b4 VSystemMediaNoAudioFilesPopupPage::InitDataToDynamicWare
void VSystemMediaNoAudioFilesPopupPage::InitDataToDynamicWare() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (!m_Textline1) {
        LogNull("m_Textline1", "InitDataToDynamicWare", 0x78);
    } else {
        m_Textline1->SetText("", 0);
    }
    if (!m_Textline2) {
        LogNull("m_Textline2", "InitDataToDynamicWare", 0x7e);
    } else {
        m_Textline2->SetText("", 0);
    }
    if (!m_btnOK) {
        LogNull("m_btnOK", "InitDataToDynamicWare", 0x84);
    } else {
        m_btnOK->SetVisibility(false);
    }
    if (!m_backgroundline) {
        LogNull("m_backgroundline", "InitDataToDynamicWare", 0x88);
    } else {
        m_backgroundline->SetVisibility(false);
    }
    if (!m_background) {
        LogNull("m_background", "InitDataToDynamicWare", 0x8c);
    } else {
        m_background->SetVisibility(true);
        display->AddPopupRect(0, -3, 800, 0x5a);
    }
    if (!m_background_second) {
        LogNull("m_background_second", "InitDataToDynamicWare", 0x93);
    } else {
        m_background_second->SetVisibility(false);
    }

    VMediaProxy* media = VMediaProxy::Instance();
    const uint8_t code = media->GetErrorCode();
    const uint32_t device = NoAudioFilesDeviceName(code);
    const bool chinese = display->GetLanguage() == kLanguageChinese;
    if (code == 2 || code == 4 || code == 6) {
        if (m_Textline1) m_Textline1->SetTextArgIds(kStrNoPlayableFiles, device, kIgdtNoArg, kIgdtNoArg);
        if (chinese) {
            if (m_Textline2) m_Textline2->SetText(kStrNoPlayableFiles2);
            if (m_background) {
                m_background->SetSize(800, 0x82);
                display->ClearPopupRects();
                display->AddPopupRect(0, -3, 800, 0x82);
            }
        }
    } else if (code == 8) {
        if (m_background) {
            m_background->SetVisibility(false);
            display->ClearPopupRects();
        }
        if (m_Textline1) m_Textline1->SetTextArgIds(kStrNoPlayableFiles, device, kIgdtNoArg, kIgdtNoArg);
        const int btn_y = chinese ? 0x61 : 0x39;
        if (chinese && m_Textline2) m_Textline2->SetText(kStrNoPlayableFiles2);
        if (m_btnOK) {
            m_btnOK->SetVisibility(true);
            m_btnOK->SetY(btn_y);
            display->AddPopupRect(0x47, btn_y, 0x292, 0x45);
        }
        if (m_backgroundline) {
            m_backgroundline->SetVisibility(true);
            m_backgroundline->SetY(chinese ? 100 : 0x3c);
        }
        if (m_background_second) {
            m_background_second->SetVisibility(true);
            if (chinese) {
                m_background_second->SetY(0xe4);
                display->AddPopupRect(0, 0xe4, 800, 0xbc);
            } else {
                m_background_second->SetY(0xbc);
                // STOCK-QUIRK: the OK button's rect again, not the
                // background's.
                display->AddPopupRect(0x47, 0x39, 0x292, 0x45);
            }
        }
    }
    media->SetErrorCode(code);
}
