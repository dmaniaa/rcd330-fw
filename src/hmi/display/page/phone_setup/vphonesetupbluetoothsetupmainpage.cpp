// Stock source: display/page/phone_setup/vphonesetupbluetoothsetupmainpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneSetupBluetoothSetupMainPage : public PhonePage {
public:
    VPhoneSetupBluetoothSetupMainPage();

private:
    virtual void Build(const BtState& state);
};

// 0x000a2b90 VPhoneSetupBluetoothSetupMainPage::VPhoneSetupBluetoothSetupMainPage
VPhoneSetupBluetoothSetupMainPage::VPhoneSetupBluetoothSetupMainPage() : PhonePage(kBtSetup) {}

void VPhoneSetupBluetoothSetupMainPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Bluetooth settings", true);
    AddButton(40, 104, 720, state.powered ? "Turn Bluetooth off" : "Turn Bluetooth on", kPower);
    if (state.powered) AddButton(40, 174, 720, "Find devices", kOpen, kSearch);
    AddButton(40, 244, 720, "Paired devices", kOpen, kPaired);
    if (state.powered) {
        AddCommandButton(40, 314, 344, state.discoverable ? "Hide this radio" : "Make radio discoverable",
                         0x0f, state.discoverable ? 0 : 1);
        AddButton(416, 314, 344, "Edit Bluetooth name", kOpen, kBtName);
    }
}

VBasePage* CreateVPhoneSetupBluetoothSetupMainPage() { return new VPhoneSetupBluetoothSetupMainPage(); }

} // namespace phone
