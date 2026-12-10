// Stock source: display/page/popup/vconfirmmediarcperrornofiles.cpp
#include "display/page/popup/vconfirmmediarcperrornofiles.h"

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

const char kFile[] = "display/page/popup/vconfirmmediarcperrornofiles.cpp";
const uint8_t kScreen = 0x77;
const uint8_t kPopIpodError = 0x17;
const uint8_t kPopNoFiles = 0x18;
const uint32_t kStrError = 0xd4aa;  // "Error: %1"
const uint32_t kStrOk = 0xd931;
const int32_t kBarBottom = 0xe5;    // touches at or below close the popup
const unsigned kLineTextIds[6] = {0x791, 0x792, 0x793, 0x794, 0x795, 0x796};
const char* const kLineNames[6] = {
    "m_Textline1", "m_Textline2", "m_Textline3", "m_Textline4", "m_Textline5", "m_Textline6",
};
const int kLineLogLines[6] = {0xfa, 0xfe, 0x102, 0x106, 0x10a, 0x10e};

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

} // namespace

// 0x002be87c VConfirmMediaErrorNoFiles::IgdtKeyHandler
// Name is ours.
unsigned VConfirmMediaErrorNoFiles::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kPopIpodError);
        display->ForceClosePage(kPopNoFiles);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x002bebf4 VConfirmMediaErrorNoFiles::VConfirmMediaErrorNoFiles
VConfirmMediaErrorNoFiles::VConfirmMediaErrorNoFiles() : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401021a4, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401021a5, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x401021a6, 0x47, 0x39, 0x292, 0x45, 1);
    if (!m_background) {
        LogNull("m_background", "VConfirmMediaErrorNoFiles", 0xe4);
    } else {
        m_background->SetSize(800, 0xe4);
    }
    if (!m_backgroundline) {
        LogNull("m_backgroundline", "VConfirmMediaErrorNoFiles", 0xe9);
    } else {
        m_backgroundline->SetY(100);
    }
    if (!m_btnOK) {
        LogNull("m_btnOK", "VConfirmMediaErrorNoFiles", 0xed);
    } else {
        m_btnOK->SetY(0x61);
        IgdtTextItem* text = m_btnOK->GetTextItem(0);
        if (text) text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (!m_lines[i]) {
            LogNull(kLineNames[i], "VConfirmMediaErrorNoFiles", kLineLogLines[i]);
            continue;
        }
        m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x002bf394 VConfirmMediaErrorNoFiles::~VConfirmMediaErrorNoFiles
VConfirmMediaErrorNoFiles::~VConfirmMediaErrorNoFiles() {}

// 0x002bf418 VConfirmMediaErrorNoFiles::Start
void VConfirmMediaErrorNoFiles::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// Stock 0x002bf440 (no decompile export).
void VConfirmMediaErrorNoFiles::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x002bf470 VConfirmMediaErrorNoFiles::TouchScreenHandler
// The bar's controls take touches on it; a release below it closes.
void VConfirmMediaErrorNoFiles::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    VBasePage::TouchScreenHandler(x, y, type);
    if (y < kBarBottom || type != 5) return;
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ClosePage(kPopIpodError);
    display->ClosePage(kPopNoFiles);
}

// Stock 0x002bf460 (no decompile export): empty.
void VConfirmMediaErrorNoFiles::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x002bf4b8 VConfirmMediaErrorNoFiles::OnOKClicked
bool VConfirmMediaErrorNoFiles::OnOKClicked() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ClosePage(kPopIpodError);
    display->ClosePage(kPopNoFiles);
    VMediaProxy::Instance()->SetErrorCode(0);
    return true;
}

// 0x002be938 VConfirmMediaErrorNoFiles::InitDataToDynamicWare
void VConfirmMediaErrorNoFiles::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (!m_lines[i]) return;
    }
    if (!m_btnOK || !m_background || !m_backgroundline) return;
    for (int i = 0; i < 6; ++i) {
        m_lines[i]->SetText("", 0);
    }
    m_btnOK->SetVisibility(true);
    m_btnOK->SetText(0, kStrOk);
    const uint32_t device = ConfirmNoFilesDeviceName(VMediaProxy::Instance()->GetErrorCode());
    if (device != 0) m_lines[0]->SetTextArgIds(kStrError, device, kIgdtNoArg, kIgdtNoArg);
    const int language = VDisplayProxy::Instance()->GetLanguage();
    if (language < 0 || language > 4) return;
    m_background->SetSize(800, 0xbc);
    m_backgroundline->SetY(0x3c);
    m_btnOK->SetY(0x39);
}
