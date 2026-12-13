// Stock source: display/page/popup/vincomingcallpop.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VIncomingCallPop : public PhonePage {
public:
    VIncomingCallPop();

private:
    virtual void Build(const BtState& state);
};

// 0x00126214 VIncomingCallPop::VIncomingCallPop
VIncomingCallPop::VIncomingCallPop() : PhonePage(kIncoming, true) {}

void VIncomingCallPop::Build(const BtState& state) {
    BuildCall(state, true);
}

VBasePage* CreateVIncomingCallPop() { return new VIncomingCallPop(); }

} // namespace phone
