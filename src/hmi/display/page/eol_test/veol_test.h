// Stock source: display/page/eol_test/veol_test.h
//
// Screen 0x27: EOL display / pattern / touch-point / gesture test page.
#ifndef RCD330_HMI_DISPLAY_PAGE_EOL_TEST_VEOL_TEST_H
#define RCD330_HMI_DISPLAY_PAGE_EOL_TEST_VEOL_TEST_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VEol_TestPage : public VBasePage {
    Q_OBJECT
public:
    VEol_TestPage();
    virtual ~VEol_TestPage();

    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void UpdateHeadlineDisplay();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private:
    void displayEolScreen(uint8_t type);
    void displayLCDScreenStyle(uint8_t style);
    void displayEOLPatternName(uint8_t pattern);
    void displayGestureTestType(uint8_t gesture_type);
    void drawPixel(int32_t x, int32_t y);
    void drawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
    void resetCanvas();

    uint8_t m_test_type;      // +0x68 (6=style, 7=pattern, 8=gesture, 10=auto-cycle, 11=exit)
    uint8_t m_lcd_style;      // +0x69
    uint8_t m_pattern;        // +0x6a
    uint8_t m_gesture_type;   // +0x6b (1=point, 2=line draw)
    int32_t m_clear_pending;  // +0x6c
    uint32_t m_clear_ticks;   // +0x70
    int32_t m_auto_cycle;     // +0x74
    uint32_t m_cycle_ticks;   // +0x78
    int32_t m_last_x;         // +0x7c
    int32_t m_last_y;         // +0x80
};

#endif // RCD330_HMI_DISPLAY_PAGE_EOL_TEST_VEOL_TEST_H
