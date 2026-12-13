// Stock source: display/page/popup/vconfirmprofileunableconnectpop.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

// 0x003823d8 VConfirmProfileUnableConnectPop::VConfirmProfileUnableConnectPop
VBasePage* CreateVConfirmProfileUnableConnectPop() {
    return new BluetoothNoticePage(kUnableConnectProfile, 0xa1, "Bluetooth connection failed",
                                   "Check your device and try again.");
}

} // namespace phone
