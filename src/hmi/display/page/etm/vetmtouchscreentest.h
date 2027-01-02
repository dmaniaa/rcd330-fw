// Stock source: display/page/etm/vetmtouchscreentest.cpp
//
// Screen 0x46: ETM Touchscreen coordinate readout & crosshair test.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMTOUCHSCREENTEST_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMTOUCHSCREENTEST_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VETMTouchScreenTestPage : public VBasePage {
    Q_OBJECT
public:
    VETMTouchScreenTestPage();
    virtual ~VETMTouchScreenTestPage();

    virtual void Start();
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_x; // +0x68
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_y; // +0x6c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMTOUCHSCREENTEST_H
