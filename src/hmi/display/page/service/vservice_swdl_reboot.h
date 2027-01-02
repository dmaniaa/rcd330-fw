// Stock source: display/page/service/vservice_swdl_reboot.cpp
//
// Screen 0xe5: SWDL rebooting / continue-after-restart interstitial.
#ifndef RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_REBOOT_H
#define RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_REBOOT_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VService_SWDLRebootPage : public VBasePage {
    Q_OBJECT
public:
    VService_SWDLRebootPage();
    virtual ~VService_SWDLRebootPage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    int32_t m_mode;                                             // +0x68
    VLoadingCtrl* m_waiting;                                    // +0x6c
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text[7];      // +0x70..+0x88
};

#endif // RCD330_HMI_DISPLAY_PAGE_SERVICE_VSERVICE_SWDL_REBOOT_H
