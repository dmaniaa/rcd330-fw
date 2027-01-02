// Stock source: display/page/eol_test/veol_test.cpp
#include "display/page/eol_test/veol_test.h"

#include <QtCore/QMutex>
#include <QtCore/QMutexLocker>
#include <QtCore/QString>
#include <string.h>

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace {

const uint8_t kScrEolTest = 0x27;
const uint32_t kBranchEolMode = 0x100049fu;
const uint32_t kBranchEolGesture = 0x10004a0u;
const uint32_t kStateEolStyle = 0x3000705u;
const uint32_t kStateEolPattern = 0x3000706u;
const uint32_t kTagTouchCanvas = 0x100381u;
const uint32_t kTagCrosshair = 0x40100d0cu;
const unsigned kTextCoordX = 0x2ccu;
const unsigned kTextCoordY = 0x2cdu;

const int32_t kCanvasW = 800;
const int32_t kCanvasH = 480;
const size_t kCanvasBytes = 0x177000u;  // 800 * 480 * 4

QMutex g_picMutex;
uint8_t* g_picBuff = 0;        // stock DAT_00a0d3e4
VEol_TestPage* g_picOwner = 0; // guards deferred-delete dtor from clobbering a live page

// 0x001fa478 scr_eol_test_hmi_gesture_test_pan_set_image_info
bool EolRuntimeImageDraw(uint16_t eidx, void (*draw)(const IgdtRuntimeImage&, void*),
                         void* draw_ctx, void* ctx) {
    (void)ctx;
    if (eidx != 0 || !draw) return false;
    QMutexLocker lock(&g_picMutex);
    if (!g_picBuff) return false;
    IgdtRuntimeImage img = {static_cast<uint16_t>(kCanvasW), static_cast<uint16_t>(kCanvasH), g_picBuff};
    draw(img, draw_ctx);
    return true;
}

void UpdateCoordLabels(int32_t x, int32_t y) {
    hmi_wrapper_igdt_set_xy(kTagCrosshair, static_cast<int16_t>(x - 4), static_cast<int16_t>(y - 4));
    hmi_wrapper_igdt_set_text_qstring(kTextCoordX, QString("X: ") + QString::number(x));
    hmi_wrapper_igdt_set_text_qstring(kTextCoordY, QString("Y: ") + QString::number(y));
}

} // namespace

// 0x001fa4d0 VEol_TestPage::VEol_TestPage
VEol_TestPage::VEol_TestPage()
    : m_test_type(0),
      m_lcd_style(0),
      m_pattern(0),
      m_gesture_type(0),
      m_clear_pending(0),
      m_clear_ticks(0),
      m_auto_cycle(0),
      m_cycle_ticks(0),
      m_last_x(0),
      m_last_y(0) {
    SetScreenId(kScrEolTest);
    VBAPProxy* bap = VBAPProxy::Instance();
    m_test_type = bap->GetEolTestType();
    m_lcd_style = bap->GetEolLcdStyle();
    m_pattern = bap->GetEolPattern();
    m_gesture_type = bap->GetEolGestureMode();

    {
        QMutexLocker lock(&g_picMutex);
        delete[] g_picBuff;
        g_picBuff = new uint8_t[kCanvasBytes];
        memset(g_picBuff, 0xff, kCanvasBytes);
        g_picOwner = this;
    }
    hmi_wrapper_igdt_set_runtime_image_callback(&EolRuntimeImageDraw, 0);
}

// 0x001fa5d0 VEol_TestPage::~VEol_TestPage
VEol_TestPage::~VEol_TestPage() {
    {
        QMutexLocker lock(&g_picMutex);
        if (g_picOwner != this) return;
    }
    // Release g_picMutex before taking IgdtLock inside clear_runtime_image_callback
    // to match EolRuntimeImageDraw's IgdtLock -> g_picMutex lock order.
    hmi_wrapper_igdt_clear_runtime_image_callback(&EolRuntimeImageDraw, 0);
    QMutexLocker lock(&g_picMutex);
    if (g_picOwner != this) return;
    delete[] g_picBuff;
    g_picBuff = 0;
    g_picOwner = 0;
}

// Outside Ghidra export (0x001fafec): VEol_TestPage::Start
void VEol_TestPage::Start() {
    VBasePage::Start();
    SetActive(true);
    displayEolScreen(m_test_type);
    hmi_wrapper_igdt_insert_page(kScrEolTest, 0, this);
}

// Outside Ghidra export (0x001fa6fc): VEol_TestPage::End
void VEol_TestPage::Stop() {
    m_auto_cycle = 0;
    m_clear_pending = 0;
    SetActive(false);
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScrEolTest, 0);
}

void VEol_TestPage::resetCanvas() {
    {
        QMutexLocker lock(&g_picMutex);
        if (g_picBuff) memset(g_picBuff, 0xff, kCanvasBytes);
    }
    hmi_wrapper_igdt_mark_dirty();
}

// 0x001fb1d8 VEol_TestPage::drawPixel
// DEVIATION: bounds-checks (x, y) to [0..799] x [0..479]; stock writes unchecked.
void VEol_TestPage::drawPixel(int32_t x, int32_t y) {
    if (x < 0 || x >= kCanvasW || y < 0 || y >= kCanvasH || !g_picBuff) return;
    const size_t off = static_cast<size_t>(x + y * kCanvasW) * 4u;
    g_picBuff[off + 0] = 0;
    g_picBuff[off + 1] = 0;
    g_picBuff[off + 2] = 0;
    g_picBuff[off + 3] = 0;
}

// 0x001fb224 VEol_TestPage::drawLine
void VEol_TestPage::drawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    QMutexLocker lock(&g_picMutex);
    if (!g_picBuff) return;
    int32_t dx = x1 - x0;
    int32_t dy = y1 - y0;
    const int32_t adx = dx < 0 ? -dx : dx;
    const int32_t ady = dy < 0 ? -dy : dy;
    if (adx < ady) {
        if (y1 < y0) {
            dx = -dx;
            dy = -dy;
            const int32_t tx = x0;
            x0 = x1;
            x1 = tx;
            const int32_t ty = y0;
            y0 = y1;
            y1 = ty;
        }
        const int32_t step_x = (dy != 0) ? ((dx << 16) / dy) : 0;
        int32_t cur_x = x0 << 16;
        for (int32_t y = y0; y <= y1; ++y) {
            drawPixel(cur_x >> 16, y);
            cur_x += step_x;
        }
    } else {
        if (x1 < x0) {
            dx = -dx;
            dy = -dy;
            const int32_t tx = x0;
            x0 = x1;
            x1 = tx;
            const int32_t ty = y0;
            y0 = y1;
            y1 = ty;
        }
        const int32_t step_y = (dx != 0) ? ((dy << 16) / dx) : 0;
        int32_t cur_y = y0 << 16;
        for (int32_t x = x0; x <= x1; ++x) {
            drawPixel(x, cur_y >> 16);
            cur_y += step_y;
        }
    }
}

// Outside Ghidra export (0x001fa9fc): VEol_TestPage::displayLCDScreenStyle
void VEol_TestPage::displayLCDScreenStyle(uint8_t style) {
    if (style == 0xff) {
        VDisplayProxy::Instance()->RemovePage(kScrEolTest);
        return;
    }
    const int idx = EolTestStyleStateIndex(style);
    if (idx >= 0) {
        hmi_wrapper_igdt_set_state(kStateEolStyle, static_cast<uint16_t>(idx));
    }
}

// Outside Ghidra export (0x001faa4c): VEol_TestPage::displayEOLPatternName
void VEol_TestPage::displayEOLPatternName(uint8_t pattern) {
    if (pattern == 0xff) {
        VDisplayProxy::Instance()->RemovePage(kScrEolTest);
        return;
    }
    const int idx = EolTestPatternStateIndex(pattern);
    if (idx >= 0) {
        hmi_wrapper_igdt_set_state(kStateEolPattern, static_cast<uint16_t>(idx));
    }
}

// Outside Ghidra export (0x001fac64): VEol_TestPage::displayGestureTestType
void VEol_TestPage::displayGestureTestType(uint8_t gesture_type) {
    if (gesture_type == 1) {
        hmi_wrapper_igdt_set_branch(kBranchEolGesture, 0);
        UpdateCoordLabels(0, 0);
    } else if (gesture_type == 2) {
        hmi_wrapper_igdt_set_branch(kBranchEolGesture, 1);
        resetCanvas();
    }
}

// Outside Ghidra export (0x001faf28): VEol_TestPage::displayEolScreen
void VEol_TestPage::displayEolScreen(uint8_t type) {
    if (type == 10) {
        m_auto_cycle = 1;
    } else {
        m_auto_cycle = 0;
        m_cycle_ticks = 0;
    }
    switch (type) {
    case 6:
        hmi_wrapper_igdt_set_branch(kBranchEolMode, 0);
        displayLCDScreenStyle(m_lcd_style);
        break;
    case 7:
        hmi_wrapper_igdt_set_branch(kBranchEolMode, 1);
        displayEOLPatternName(m_pattern);
        break;
    case 8:
        hmi_wrapper_igdt_set_branch(kBranchEolMode, 2);
        displayGestureTestType(m_gesture_type);
        break;
    case 10:
        hmi_wrapper_igdt_set_branch(kBranchEolMode, 1);
        displayEOLPatternName(1);
        break;
    default:
        break;
    }
}

// 0x001fb330 VEol_TestPage::TouchScreenEvent
void VEol_TestPage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    VBasePage::TouchScreenHandler(x, y, type);
    if (!IsActive()) return;
    switch (m_test_type) {
    case 6:
    case 7:
    case 10:
        if (type == 5) {
            VDisplayProxy::Instance()->RemovePage(kScrEolTest);
        }
        break;
    case 8:
        if (type == 3) {
            m_clear_pending = 0;
            m_clear_ticks = 0;
            m_last_x = x;
            m_last_y = y;
            resetCanvas();
        } else if (type == 4) {
            drawLine(m_last_x, m_last_y, x, y);
            m_last_x = x;
            m_last_y = y;
            hmi_wrapper_igdt_mark_dirty();
        } else if (type == 5) {
            drawLine(m_last_x, m_last_y, x, y);
            m_last_x = 0;
            m_last_y = 0;
            m_clear_pending = 1;
            m_clear_ticks = 0;
            hmi_wrapper_igdt_mark_dirty();
        }
        break;
    default:
        break;
    }
}

// 0x001fa718 VEol_TestPage::IgdtTouchScreenHandler
bool VEol_TestPage::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (VBasePage::DispatchIgdtTouch(tag, ev)) return true;
    if (tag == kTagTouchCanvas) {
        if ((ev.type & 0xffu) == IGDT_TOUCH_PRESS) {
            UpdateCoordLabels(ev.x, ev.y);
        }
        return true;
    }
    return false;
}

// Outside Ghidra export (0x001fb00c): VEol_TestPage::ReceiveMsg
void VEol_TestPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBap || msg.grp != 0x7b) return;
    if (msg.sub != 0x08) return;
    VBAPProxy* bap = VBAPProxy::Instance();
    m_test_type = bap->GetEolTestType();
    m_lcd_style = bap->GetEolLcdStyle();
    m_pattern = bap->GetEolPattern();
    m_gesture_type = bap->GetEolGestureMode();
    if (m_test_type == 11) {
        m_auto_cycle = 0;
        m_cycle_ticks = 0;
        VDisplayProxy::Instance()->RemovePage(kScrEolTest);
        return;
    }
    displayEolScreen(m_test_type);
}

// 0x001faba8 VEol_TestPage::TimeOut
void VEol_TestPage::UpdateHeadlineDisplay() {
    if (m_clear_pending == 1) {
        ++m_clear_ticks;
        if (m_clear_ticks > 99) {
            resetCanvas();
            m_clear_ticks = 0;
            m_clear_pending = 0;
        }
    }
    if (m_auto_cycle != 1) return;
    ++m_cycle_ticks;
    const uint8_t pattern = EolTestAutoCyclePattern(m_cycle_ticks);
    displayEOLPatternName(pattern);
}

// Outside Ghidra export (0x001fa414): hmi_eol_test_event_handler
unsigned VEol_TestPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    if (key == 6 || (key == 2 && state == 4)) {
        VDisplayProxy::Instance()->RemovePage(kScrEolTest);
        hmi_wrapper_igdt_release_key(key);
        return 1;
    }
    return 0;
}
