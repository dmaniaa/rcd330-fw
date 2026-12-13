// Stock source: display/page/popup/vphoneactivecallhandoverpop.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneActiveCallHandoverPop : public PhonePage {
public:
    VPhoneActiveCallHandoverPop();

private:
    virtual void Build(const BtState& state);
};

// 0x0018a4fc VPhoneActiveCallHandoverPop::VPhoneActiveCallHandoverPop
VPhoneActiveCallHandoverPop::VPhoneActiveCallHandoverPop() : PhonePage(kHandover, true) {}

void VPhoneActiveCallHandoverPop::Build(const BtState& state) {
    AddText(150, 148, 500, 56, "Transfer call to phone", true);
    if (!state.private_audio) AddCommandButton(160, 290, 224, "Transfer", 0x11, 1);
    AddButton(416, 290, 224, "End call", kHangUp);
}

VBasePage* CreateVPhoneActiveCallHandoverPop() { return new VPhoneActiveCallHandoverPop(); }

} // namespace phone
