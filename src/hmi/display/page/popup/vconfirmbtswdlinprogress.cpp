// Stock source: display/page/popup/vconfirmbtswdlinprogress.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

// 0x0023afa4 vconfirmbtswdlinprogress::vconfirmbtswdlinprogress
VBasePage* Createvconfirmbtswdlinprogress() {
    return new BluetoothNoticePage(kBtPairingInProgress, 0x4d, "Bluetooth pairing in progress",
                                   "Wait for pairing to finish.");
}

} // namespace phone
