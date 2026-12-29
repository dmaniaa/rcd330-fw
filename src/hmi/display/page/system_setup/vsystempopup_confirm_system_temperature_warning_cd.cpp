// Stock source: display/page/system_setup/vsystempopup_confirm_system_temperature_warning_cd.cpp
#include "display/page/system_setup/vsystempopup_confirm_system_temperature_warning_cd.h"

// Stock 0x0016242c (no decompile export): hmi_popup_confirm_system_temperature_waring_cd_event_handler.
unsigned VSystemPopupConfirmSystemTemperatureWarningCDPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00162434 VSystemPopupConfirmSystemTemperatureWarningCDPage::VSystemPopupConfirmSystemTemperatureWarningCDPage
VSystemPopupConfirmSystemTemperatureWarningCDPage::VSystemPopupConfirmSystemTemperatureWarningCDPage() {}

// 0x0016239c VSystemPopupConfirmSystemTemperatureWarningCDPage::~VSystemPopupConfirmSystemTemperatureWarningCDPage
VSystemPopupConfirmSystemTemperatureWarningCDPage::~VSystemPopupConfirmSystemTemperatureWarningCDPage() {}

// Stock 0x00162388 (no decompile export): VSystemPopupConfirmSystemTemperatureWarningCDPage::Start.
// STOCK-QUIRK: RCD 330 has no CD drive; stock Start calls VBasePage::Start without inserting screen 0xbf.
void VSystemPopupConfirmSystemTemperatureWarningCDPage::Start() {
    VBasePage::Start();
}

// Stock 0x00162384 (no decompile export): VSystemPopupConfirmSystemTemperatureWarningCDPage::End.
void VSystemPopupConfirmSystemTemperatureWarningCDPage::Stop() {
    VBasePage::Stop();
}

// Stock 0x00162378 (no decompile export): VSystemPopupConfirmSystemTemperatureWarningCDPage::TouchScreenEvent.
void VSystemPopupConfirmSystemTemperatureWarningCDPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    (void)x;
    (void)y;
    (void)type;
}

// Stock 0x0016236c (no decompile export): VSystemPopupConfirmSystemTemperatureWarningCDPage::ReceiveMsg.
void VSystemPopupConfirmSystemTemperatureWarningCDPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}
