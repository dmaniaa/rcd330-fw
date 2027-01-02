// Stock source: display/page/etm/vetmcarmucodepage.cpp
//
// Screen 0x31: ETM Car MU code page (legacy stub in 5624_vw).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARMUCODEPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARMUCODEPAGE_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VETMCarMuCodePage : public VBasePage {
    Q_OBJECT
public:
    VETMCarMuCodePage();
    virtual ~VETMCarMuCodePage();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMCARMUCODEPAGE_H
