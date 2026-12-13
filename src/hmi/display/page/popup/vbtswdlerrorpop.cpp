// Stock source: display/page/popup/vbtswdlerrorpop.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

// 0x0018bc9c VBTSwdlErrorPop::VBTSwdlErrorPop
VBasePage* CreateVBTSwdlErrorPop() {
    // Media Setup uses slot 0x42 when discovery is busy (0x000a6b98).
    return new BluetoothNoticePage(kBtSearchInProgress, 0x42, "Bluetooth search in progress",
                                   "Wait for the search to finish.");
}

} // namespace phone
