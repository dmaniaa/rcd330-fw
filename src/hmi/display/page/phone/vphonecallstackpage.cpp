// Stock source: display/page/phone/vphonecallstackpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneCallStackPage : public PhonePage {
public:
    VPhoneCallStackPage();

private:
    virtual void Build(const BtState& state);
};

// 0x0010a810 VPhoneCallStackPage::VPhoneCallStackPage
VPhoneCallStackPage::VPhoneCallStackPage() : PhonePage(kRecent) {}

void VPhoneCallStackPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Recent calls", true);
    BuildList(state.recent, "No recent calls");
}

VBasePage* CreateVPhoneCallStackPage() { return new VPhoneCallStackPage(); }

} // namespace phone
