// Stock source: display/page/popup/vconfirmprofileunableconnectpop.cpp
#include "display/page/popup/vconfirmprofileunableconnectpop.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xbd;
const uint8_t kSlot = 0xa1;
const unsigned kLineTextIds[6] = {0x9a7, 0x9a8, 0x9a9, 0x9aa, 0x9ab, 0x9ac};

} // namespace

// 0x00381ed8 VConfirmProfileUnableConnectPop::IgdtKeyHandler
unsigned VConfirmProfileUnableConnectPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x003823d8 VConfirmProfileUnableConnectPop::VConfirmProfileUnableConnectPop
VConfirmProfileUnableConnectPop::VConfirmProfileUnableConnectPop() : m_backgroundline(0), m_background(0), m_btn_ok(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401024fe, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401024ff, 0x4e, 0x3c, 0x283, 3, 0);
    m_btn_ok = ControlCreator::CreateButton(this, kScreen, 0x40102500, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btn_ok) {
        if (IgdtTextItem* t = m_btn_ok->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_ok, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00382a70 VConfirmProfileUnableConnectPop::~VConfirmProfileUnableConnectPop
VConfirmProfileUnableConnectPop::~VConfirmProfileUnableConnectPop() {}

// 0x00382af4 VConfirmProfileUnableConnectPop::Start
void VConfirmProfileUnableConnectPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// Stock 0x00382b1c (VConfirmProfileUnableConnectPop::Stop; no decompile export)
void VConfirmProfileUnableConnectPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00382b64 VConfirmProfileUnableConnectPop::TouchScreenHandler
void VConfirmProfileUnableConnectPop::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    if (m_btn_ok) {
        const int32_t bx = m_btn_ok->GetAbsX();
        const int32_t by = m_btn_ok->GetAbsY();
        if (x >= bx && x <= bx + m_btn_ok->GetWidth() && y >= by && y <= by + m_btn_ok->GetHeight()) return;
    }
    if (type == 5 && IsActive()) VDisplayProxy::Instance()->ForceClosePage(kSlot);
}

void VConfirmProfileUnableConnectPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x00382b44 VConfirmProfileUnableConnectPop::OnOKClicked
bool VConfirmProfileUnableConnectPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00381f54 VConfirmProfileUnableConnectPop::InitDataToDynamicWare
void VConfirmProfileUnableConnectPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btn_ok) m_btn_ok->SetText(0, 0x1b30e);
    // Default to CarPlay text when no projection proxy is active yet.
    const uint32_t s[4] = {0x1b31d, 0x1b3dd, 0x1b46f, 0x1b4f9};
    if (m_lines[0]) m_lines[0]->SetText(s[0]);
    if (m_lines[1]) m_lines[1]->SetText(s[1]);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btn_ok) m_btn_ok->SetY(0x61);
    } else if (lang == 0 || lang == 4) {
        if (m_lines[2]) m_lines[2]->SetText(s[2]);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btn_ok) m_btn_ok->SetY(0x89);
    } else {
        if (m_lines[2]) m_lines[2]->SetText(s[2]);
        if (m_lines[3]) m_lines[3]->SetText(s[3]);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btn_ok) m_btn_ok->SetY(0xb1);
    }
}
