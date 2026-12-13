// Stock source: display/page/phone_setup/vphonesetupinternalringtonepage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneSetupInternalRingTonePage : public PhonePage {
public:
    VPhoneSetupInternalRingTonePage();

private:
    virtual void Build(const BtState& state);
};

// 0x000ed600 VPhoneSetupInternalRingTonePage::VPhoneSetupInternalRingTonePage
VPhoneSetupInternalRingTonePage::VPhoneSetupInternalRingTonePage() : PhonePage(kRingtone) {}

void VPhoneSetupInternalRingTonePage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Ringtone", true);
    for (int i = 1; i <= 5; ++i) {
        QString label = QString("Ringtone %1").arg(i);
        if (state.ringtone == i) label += "  (selected)";
        AddCommandButton(40, 96 + (i - 1) * 58, 720, label, 0x37, i);
    }
}

VBasePage* CreateVPhoneSetupInternalRingtonePage() { return new VPhoneSetupInternalRingTonePage(); }

} // namespace phone
