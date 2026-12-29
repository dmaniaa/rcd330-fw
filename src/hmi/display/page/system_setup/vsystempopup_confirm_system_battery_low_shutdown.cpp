// Stock source: display/page/system_setup/vsystempopup_confirm_system_battery_low_shutdown.cpp
#include "display/page/system_setup/vsystempopup_confirm_system_battery_low_shutdown.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xbe;
const unsigned kLineTextIds[6] = {0x9ae, 0x9af, 0x9b0, 0x9b1, 0x9b2, 0x9b3};

void UpdateStandbyBackdrop() {
    VPowerProxy* pwr = VPowerProxy::Instance();
    const uint8_t ps = pwr->GetPowerState();
    const bool run_or_clock = pwr->GetRemoteWakeFlag() != 0 ||
                              ps == 3 || ps == 6 || ps == 0x0c ||
                              VDisplayProxy::Instance()->GetCurDisplayPage() == 0x12;
    const bool show_backdrop = !run_or_clock || pwr->GetHmiReadyFlag() == 0;
    hmi_wrapper_igdt_set_state(0x3001342, show_backdrop ? 1 : 0);
}

} // namespace

// Stock 0x00160fa4 (no decompile export): hmi_popup_confirm_system_battery_low_shutdown_event_handler.
unsigned VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x0016117c VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::VSystemPopupConfirmSystemBatteryLowShutdownPopupPage
VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::VSystemPopupConfirmSystemBatteryLowShutdownPopupPage()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102506, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102507, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetY(100);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x40102508, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        m_btnOK->SetY(0x61);
        if (IgdtTextItem* txt = m_btnOK->GetTextItem(0)) {
            txt->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00161924 VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::~VSystemPopupConfirmSystemBatteryLowShutdownPopupPage
VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::~VSystemPopupConfirmSystemBatteryLowShutdownPopupPage() {}

// 0x001619a8 VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::Start
void VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    UpdateStandbyBackdrop();
    InitDataToDynamicWare();
}

void VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001619f0 VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::ReceiveMsg
void VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x01 && msg.len >= 3) {
        const uint8_t mode = msg.data[0];
        const bool show_backdrop = VPowerProxy::Instance()->GetRemoteWakeFlag() == 0 &&
                                   mode != 3 && mode != 6 && mode != 0x0c &&
                                   VDisplayProxy::Instance()->GetCurDisplayPage() != 0x12;
        hmi_wrapper_igdt_set_state(0x3001342, show_backdrop ? 1 : 0);
    }
}

// 0x00161a84 VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::OnOKClicked
void VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(0x6b);
}

// 0x00160fac VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::InitDataToDynamicWare
void VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x12895);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x128a4);
    if (m_lines[1]) m_lines[1]->SetText(0x12971);
    const int lang = hmi_wrapper_igdt_get_lang();
    if (lang == 2 || lang == 3 || lang == 4) {
        if (m_lines[2]) m_lines[2]->SetText(0x12a3f);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
    } else {
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnOK) m_btnOK->SetY(0x61);
    }
}
