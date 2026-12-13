// Stock source: display/page/popup/vinfoscontacterrgeneralpop.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

// 0x001aa530 VInfoScontactErrGeneralPop::VInfoScontactErrGeneralPop
VBasePage* CreateVInfoScontactErrGeneralPop() {
    // The stock notice starts with 250 display ticks (0x001aa398).
    return new BluetoothNoticePage(kBtIgnitionRequired, 0x51, "Bluetooth unavailable",
                                   "Switch on the ignition to use Bluetooth.", 250);
}

} // namespace phone
