// Stock source: display/page/diag/vdiag_displaytest.cpp
//
// Screen 0x25: PQ diagnostic display test (cycles red/green/blue/white every 4 s).
#ifndef RCD330_HMI_DISPLAY_PAGE_DIAG_VDIAG_DISPLAYTEST_H
#define RCD330_HMI_DISPLAY_PAGE_DIAG_VDIAG_DISPLAYTEST_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class vdiag_displaytest : public VBasePage {
    Q_OBJECT
public:
    vdiag_displaytest();
    virtual ~vdiag_displaytest();

    virtual void Start();
    virtual void Stop();
    virtual void UpdateHeadlineDisplay();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    uint8_t m_style;  // +0x68 (0=red, 1=green, 2=blue, 3=white)
    uint8_t m_ticks;  // +0x69 (counts down from 200 * 20 ms = 4 s)
};

#endif // RCD330_HMI_DISPLAY_PAGE_DIAG_VDIAG_DISPLAYTEST_H
