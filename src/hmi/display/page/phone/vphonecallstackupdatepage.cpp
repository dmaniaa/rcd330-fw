// Stock source: display/page/phone/vphonecallstackupdatepage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneCallStackUpdatePage : public PhonePage {
public:
    VPhoneCallStackUpdatePage();

private:
    virtual void Build(const BtState& state);
};

// 0x002374b8 VPhoneCallStackUpdatePage::VPhoneCallStackUpdatePage
VPhoneCallStackUpdatePage::VPhoneCallStackUpdatePage() : PhonePage(kRecentLoading) {}

void VPhoneCallStackUpdatePage::Build(const BtState& state) {
    (void)state;
    AddText(28, 22, 700, 58, "Recent calls", true);
    AddText(28, 110, 700, 48, "Loading recent calls");
}

VBasePage* CreateVPhoneCallStackUpdatePage() { return new VPhoneCallStackUpdatePage(); }

} // namespace phone
