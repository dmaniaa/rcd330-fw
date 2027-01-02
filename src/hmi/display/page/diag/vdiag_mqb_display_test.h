// Stock source: display/page/diag/vdiag_mqb_display_test.h
//
// Screen 0x59: MQB diagnostic display test (patterns 1..9 selected via 0x73:0x1a).
#ifndef RCD330_HMI_DISPLAY_PAGE_DIAG_VDIAG_MQB_DISPLAY_TEST_H
#define RCD330_HMI_DISPLAY_PAGE_DIAG_VDIAG_MQB_DISPLAY_TEST_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class vdiag_mqb_displaytest : public VBasePage {
    Q_OBJECT
public:
    vdiag_mqb_displaytest();
    virtual ~vdiag_mqb_displaytest();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void ApplyCurrentPattern();
};

#endif // RCD330_HMI_DISPLAY_PAGE_DIAG_VDIAG_MQB_DISPLAY_TEST_H
