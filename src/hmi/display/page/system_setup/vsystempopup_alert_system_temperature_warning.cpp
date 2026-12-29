// Stock source: display/page/system_setup/vsystempopup_alert_system_temperature_warning.cpp
#include "display/page/system_setup/vsystempopup_alert_system_temperature_warning.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x98;
const unsigned kLineTextIds[6] = {0x874, 0x875, 0x876, 0x877, 0x878, 0x879};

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

// Stock 0x0016271c (no decompile export): hmi_popup_alert_system_temperature_warning_event_handler.
unsigned VSystemPopupAlertSystemTemperatureWarningPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00162884 VSystemPopupAlertSystemTemperatureWarningPage::VSystemPopupAlertSystemTemperatureWarningPage
VSystemPopupAlertSystemTemperatureWarningPage::VSystemPopupAlertSystemTemperatureWarningPage()
    : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401022a2, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0xd2);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001624d4 VSystemPopupAlertSystemTemperatureWarningPage::~VSystemPopupAlertSystemTemperatureWarningPage
VSystemPopupAlertSystemTemperatureWarningPage::~VSystemPopupAlertSystemTemperatureWarningPage() {}

// 0x0016285c VSystemPopupAlertSystemTemperatureWarningPage::Start
void VSystemPopupAlertSystemTemperatureWarningPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    UpdateStandbyBackdrop();
    InitDataToDynamicWare();
}

void VSystemPopupAlertSystemTemperatureWarningPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0016255c VSystemPopupAlertSystemTemperatureWarningPage::ReceiveMsg
void VSystemPopupAlertSystemTemperatureWarningPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x01 && msg.len >= 3) {
        const uint8_t mode = msg.data[0];
        const bool show_backdrop = VPowerProxy::Instance()->GetRemoteWakeFlag() == 0 &&
                                   mode != 3 && mode != 6 && mode != 0x0c &&
                                   VDisplayProxy::Instance()->GetCurDisplayPage() != 0x12;
        hmi_wrapper_igdt_set_state(0x3001342, show_backdrop ? 1 : 0);
    }
}

// 0x00162724 VSystemPopupAlertSystemTemperatureWarningPage::InitDataToDynamicWare
void VSystemPopupAlertSystemTemperatureWarningPage::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x12d87);
    if (m_lines[1]) m_lines[1]->SetText(0x12e24);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang >= 0 && lang <= 4 && m_background) {
        m_background->SetSize(800, 0x82);
    }
}
