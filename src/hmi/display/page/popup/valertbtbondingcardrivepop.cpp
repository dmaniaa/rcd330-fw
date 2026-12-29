// Stock source: display/page/popup/valertbtbondingcardrivepop.cpp
#include "display/page/popup/valertbtbondingcardrivepop.h"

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

const uint8_t kScreen = 0x81;
const uint8_t kSlot = 0x31;
const unsigned kLineTextIds[6] = {0x7cb, 0x7cc, 0x7cd, 0x7ce, 0x7cf, 0x7d0};

} // namespace

// 0x0019c90c scr_popup_alert_bt_bonding_car_drive_present_handler
unsigned VAlertBTBondingCarDrivePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0019cca0 VAlertBTBondingCarDrivePop::VAlertBTBondingCarDrivePop
VAlertBTBondingCarDrivePop::VAlertBTBondingCarDrivePop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401021d5, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401021d6, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x401021d7, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x0019d41c VAlertBTBondingCarDrivePop::~VAlertBTBondingCarDrivePop
VAlertBTBondingCarDrivePop::~VAlertBTBondingCarDrivePop() {}

// 0x0019d4a0 VAlertBTBondingCarDrivePop::Start
void VAlertBTBondingCarDrivePop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VAlertBTBondingCarDrivePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0019d638 VAlertBTBondingCarDrivePop::TouchScreenHandler
void VAlertBTBondingCarDrivePop::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    VBasePage::TouchScreenHandler(x, y, type);
    if (type != 5 || !IsActive()) return;
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    const uint32_t uy = static_cast<uint32_t>(y);
    const uint32_t ux = static_cast<uint32_t>(x);
    if (lang == 1 || lang == 2) {
        if (ux - 0xe6u < 0x155u && uy - 0xb0u < 0x61u) return;
    } else {
        if (ux - 0xe6u < 0x155u && uy - 0xe4u < 0x61u) return;
    }
    VDisplayProxy::Instance()->ForceClosePage(kSlot);
}

// 0x0019d6f8 VAlertBTBondingCarDrivePop::OnOKClicked
bool VAlertBTBondingCarDrivePop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0019c9a0 VAlertBTBondingCarDrivePop::InitDataToDynamicWare
void VAlertBTBondingCarDrivePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x111db);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x111ea);
    if (m_lines[1]) m_lines[1]->SetText(0x1127d);
    if (m_lines[2]) m_lines[2]->SetText(0x11318);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1 || lang == 2) {
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
    } else {
        if (m_lines[3]) m_lines[3]->SetText(0x113aa);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnOK) m_btnOK->SetY(0xb1);
    }
}
