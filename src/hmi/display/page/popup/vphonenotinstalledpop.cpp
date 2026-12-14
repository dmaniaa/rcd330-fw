// Stock source: display/page/popup/vphonenotinstalledpop.cpp
#include "display/page/popup/vphonenotinstalledpop.h"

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

const uint8_t kScreen = 0x92;
const uint8_t kSlot = 0x29;
const unsigned kLineTextIds[6] = {0x84c, 0x84d, 0x84e, 0x84f, 0x850, 0x851};

} // namespace

// 0x0018459c VPhoneNotInstalledPop::IgdtKeyHandler
unsigned VPhoneNotInstalledPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysApp, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00184ba4 VPhoneNotInstalledPop::VPhoneNotInstalledPop
VPhoneNotInstalledPop::VPhoneNotInstalledPop() : m_backgroundline(0), m_background(0), m_btn_ok(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102280, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102281, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btn_ok = ControlCreator::CreateButton(this, kScreen, 0x40102282, 0x47, 0x39, 0x292, 0x45, 1);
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

// 0x00185318 VPhoneNotInstalledPop::~VPhoneNotInstalledPop
VPhoneNotInstalledPop::~VPhoneNotInstalledPop() {}

// 0x0018539c VPhoneNotInstalledPop::Start
void VPhoneNotInstalledPop::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// Stock 0x001853c4 (VPhoneNotInstalledPop::Stop; no decompile export)
void VPhoneNotInstalledPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0018540c VPhoneNotInstalledPop::TouchScreenHandler
void VPhoneNotInstalledPop::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    if (m_btn_ok) {
        const int32_t bx = m_btn_ok->GetAbsX();
        const int32_t by = m_btn_ok->GetAbsY();
        if (x >= bx && x <= bx + m_btn_ok->GetWidth() && y >= by && y <= by + m_btn_ok->GetHeight()) return;
    }
    if (type == 5 && IsActive()) VDisplayProxy::Instance()->ForceClosePage(kSlot);
}

void VPhoneNotInstalledPop::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x001853ec VPhoneNotInstalledPop::OnOKClicked
bool VPhoneNotInstalledPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0018461c VPhoneNotInstalledPop::InitDataToDynamicWare
void VPhoneNotInstalledPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btn_ok) {
        m_btn_ok->SetVisibility(true);
        m_btn_ok->SetText(0, 0x1260c);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x1261b);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang >= 0 && lang <= 4) {
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetY(0x3c);
        if (m_btn_ok) m_btn_ok->SetY(0x39);
    }
}
