// Stock source: display/page/eol_test/veol_touch_panel_test.h
//
// Screen 0x28: EOL 5-zone touch panel test grid.
#ifndef RCD330_HMI_DISPLAY_PAGE_EOL_TEST_VEOL_TOUCH_PANEL_TEST_H
#define RCD330_HMI_DISPLAY_PAGE_EOL_TEST_VEOL_TOUCH_PANEL_TEST_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VEolTouchPanelTestPage : public VBasePage {
    Q_OBJECT
public:
    VEolTouchPanelTestPage();
    virtual ~VEolTouchPanelTestPage();

    virtual void Start();
    virtual void Stop();
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void updateTouchCount();

    uint8_t m_touch_mask;  // +0x68 (bits 0..4; completes at 0x1f)
};

#endif // RCD330_HMI_DISPLAY_PAGE_EOL_TEST_VEOL_TOUCH_PANEL_TEST_H
