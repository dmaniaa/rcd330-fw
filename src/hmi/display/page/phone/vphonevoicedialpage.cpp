// Stock source: display/page/phone/vphonevoicedialpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneVoiceDialPage : public PhonePage {
public:
    VPhoneVoiceDialPage();

private:
    virtual void Build(const BtState& state);
};

// 0x001cc8c4 VPhoneVoiceDialPage::VPhoneVoiceDialPage
VPhoneVoiceDialPage::VPhoneVoiceDialPage() : PhonePage(kVoiceDial) {}

void VPhoneVoiceDialPage::Build(const BtState& state) {
    (void)state;
    AddText(28, 22, 700, 58, "Voice dial", true);
    AddCommandButton(40, 174, 320, "Cancel voice dialing", 0x4d);
}

VBasePage* CreateVPhoneVoiceDialPage() { return new VPhoneVoiceDialPage(); }

} // namespace phone
