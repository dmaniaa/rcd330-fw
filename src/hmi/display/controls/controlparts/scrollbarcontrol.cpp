// Stock source: display/controls/controlparts/scrollbarcontrol.cpp
#include "display/controls/controlparts/scrollbarcontrol.h"

#include <QtCore/QMetaType>

#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/list_math.h"
#include "display/page/base/basepage.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

#define SCROLLBAR_NULL_LOG(what, func, line)                                                      \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/scrollbarcontrol.cpp", func, line,    \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {
// Screens whose scrollbar shows even when the page is not active.
const uint8_t kScrollScreens[] = {0x60, 0xfb, 0x6b};
// Hold / tap below the indicator pages down only past its bottom edge
// (stock compares with indicator y + 0x38).
const int32_t kIndicatorReach = 0x38;
} // namespace

// 0x002e1b48 Scrollbar::Scrollbar
Scrollbar::Scrollbar(uint32_t tag, uint32_t move_id, IgdtButton* up, IgdtButton* down, Slider* indicator,
                     IgdtButton* background, int32_t first, int32_t count, int32_t visible)
    : ComplexControl(0x2c3, 0x3f, 0x5d, 0x1a1, ItemContainer(), tag, move_id),
      m_up(up),
      m_down(down),
      m_indicator(indicator),
      m_background(background),
      m_first(first),
      m_count(count),
      m_visible(visible),
      m_step(0),
      m_dragging(false),
      m_min_start(0),
      m_free_start(false),
      m_hold_dir(0) {
    AddChild(m_up);
    AddChild(m_down);
    AddChild(m_indicator);
    AddChild(m_background);
    qRegisterMetaType<int32_t>("int32_t");
    // The method strings are stock's literals byte for byte (spacing
    // included), as SIGNAL()/SLOT() would produce from stock's source.
    connect(m_background, "2SigClicked(Item*,int32_t,int32_t,int32_t)", this,
            "1OnScorllbarbgPress(Item*,int32_t,int32_t,int32_t)");
    connect(m_up, "2SigClicked(Item*,int32_t,int32_t,int32_t)", this,
            "1OnUpbuttonRelease(Item* ,int32_t, int32_t,int32_t)");
    connect(m_down, "2SigClicked(Item*,int32_t,int32_t,int32_t)", this,
            "1OnDownbuttonRelease(Item* ,int32_t, int32_t,int32_t)");
    connect(m_indicator, "2SigSliding(Item *, int32_t, int32_t)", this, "1OnIndicatorForPage(Item*, int32_t, int32_t)");
    connect(m_indicator, "2SigEndSliding(Item *, int32_t, int32_t)", this, "1OnIndStopDrag(Item*, int32_t, int32_t)");
    connect(m_background, "2SigHold(Item*,int32_t,int32_t)", this, "1OnScorllbarbgHold(Item*,int32_t,int32_t)");
    connect(m_up, "2SigHold(Item*,int32_t,int32_t)", this, "1OnUpbuttonHold(Item* ,int32_t, int32_t)");
    connect(m_down, "2SigHold(Item*,int32_t,int32_t)", this, "1OnDownbuttonHold(Item* ,int32_t, int32_t)");
    connect(m_background, "2SigRelease(Item *, int32_t, int32_t, int32_t)", this, "1OnScorllbarbgRelease()");
}

// 0x002e1e04 Scrollbar::SetVisibility
void Scrollbar::SetVisibility(bool visible) {
    VBasePage* page = dynamic_cast<VBasePage*>(GetParentItem());
    if (!page) {
        SCROLLBAR_NULL_LOG("pPage", "SetVisibility", 0x75);
        return;
    }
    if (!page->IsActive()) {
        bool listed = false;
        for (size_t i = 0; i < sizeof(kScrollScreens); ++i) {
            if (VPageManager::Instance()->IsScreenShown(kScrollScreens[i])) {
                listed = true;
                break;
            }
        }
        if (!listed) return;
    }
    if (visible) {
        emit SigScrollBarDisplayed(true);
        ItemBase::SetVisibility(true);
    } else {
        ItemBase::SetVisibility(false);
        emit SigScrollBarDisplayed(false);
    }
}

// 0x002e2090 Scrollbar::SetStep
void Scrollbar::SetStep(int32_t step) {
    m_step = step;
    if (step < 1 || m_visible < 1) return;
    m_visible = step * (m_visible / step);
}

// 0x002e20c4 Scrollbar::GetStep
int32_t Scrollbar::GetStep() const {
    return m_step;
}

// 0x002e20d4 Scrollbar::EmitStartIndex
void Scrollbar::EmitStartIndex() {
    if (m_free_start && m_first < m_min_start) m_first = m_min_start;
    emit SigStartlistindex(this, m_first, 0);
}

// STOCK-QUIRK: unlike OnIndStopDrag, a step of 0 maps every drag position
// to index 0 here; the first SigSliding moves after a press are skipped
// (the slider's move count).
// 0x002e2118 Scrollbar::OnIndicatorForPage
void Scrollbar::OnIndicatorForPage(Item* item, int32_t x, int32_t y) {
    (void)item;
    (void)x;
    if (!m_indicator) {
        SCROLLBAR_NULL_LOG("m_Indicatorbutton", "OnIndicatorForPage", 0x197);
    } else {
        if (m_indicator->GetMoveCount() != 0) m_indicator->SetMoveCount(m_indicator->GetMoveCount() - 1);
        if (m_indicator->GetMoveCount() != 0) return;
    }
    m_dragging = true;
    int32_t ry = 0;
    int32_t rh = 0;
    if (!m_indicator) {
        SCROLLBAR_NULL_LOG("m_Indicatorbutton", "OnIndicatorForPage", 0x1ac);
    } else {
        m_indicator->GetRange(0, &ry, 0, &rh);
    }
    if (m_visible >= m_count) return;
    const int32_t range = m_count - m_visible;
    const int32_t v = m_step == 0 ? 0 : ScrollIndexFromDrag(y - ry, rh, m_count, m_visible, m_step);
    m_first = v < range ? v : range;
    EmitStartIndex();
}

// 0x002e22f4 Scrollbar::OnScorllbarbgRelease
void Scrollbar::OnScorllbarbgRelease() {
    m_hold_dir = 0;
}

// STOCK-QUIRK: the offset is capped at y + h (the bottom of the travel)
// rather than at h, so the cap never bites for a first index in range.
// 0x002e2300 Scrollbar::CalcIndicatorPos
void Scrollbar::CalcIndicatorPos() {
    int32_t ry = 0;
    int32_t rh = 0;
    if (!m_indicator) {
        SCROLLBAR_NULL_LOG("m_Indicatorbutton", "CalcIndicatorPos", 0x2b2);
    } else {
        m_indicator->GetRange(0, &ry, 0, &rh);
    }
    if (m_visible >= m_count) return;
    if (!m_indicator) {
        SCROLLBAR_NULL_LOG("m_Indicatorbutton", "CalcIndicatorPos", 0x2c9);
        return;
    }
    int32_t pos = ScrollIndicatorPos(m_first, m_count, m_visible, rh, 0);
    if (ry + rh < pos) pos = ry + rh;
    m_indicator->MoveTo(Moveable().GetRelaX(), ry + pos);
}

// 0x002e247c Scrollbar::OnScorllbarbgHold
void Scrollbar::OnScorllbarbgHold(Item* item, int32_t x, int32_t y) {
    (void)item;
    (void)x;
    if (!m_indicator) {
        SCROLLBAR_NULL_LOG("m_Indicatorbutton", "OnScorllbarbgHold", 0x26f);
        return;
    }
    const int32_t ind_y = m_indicator->Moveable().GetRelaY();
    if (y < ind_y && m_hold_dir < 1) {
        m_first = m_visible < m_first ? m_first - m_visible : 0;
        m_hold_dir = -1;
    } else if (ind_y + kIndicatorReach < y && m_hold_dir >= 0) {
        const int32_t next = m_visible + m_first;
        const int32_t last = m_count - m_visible;
        m_first = next < last ? next : last;
        m_hold_dir = 1;
    }
    EmitStartIndex();
    CalcIndicatorPos();
}

// 0x002e25b8 Scrollbar::OnDownbuttonRelease
void Scrollbar::OnDownbuttonRelease(Item* item, int32_t x, int32_t y, int32_t press_type) {
    (void)item;
    (void)x;
    (void)y;
    if (press_type != 0) return;   // the release that ends a hold
    const int32_t last = m_count - m_visible;
    if (m_first < last) {
        const int32_t next = m_first + m_step;
        m_first = next < last ? next : last;
    }
    EmitStartIndex();
    CalcIndicatorPos();
}

// Not a deviation: stock passes press_type 0 explicitly (`mov r12, #0;
// str r12, [sp]`), so every hold repeat steps like a short click, while
// the click that ends a hold carries PRESS_HOLD and is ignored.
// 0x002e260c Scrollbar::OnDownbuttonHold
void Scrollbar::OnDownbuttonHold(Item* item, int32_t x, int32_t y) {
    OnDownbuttonRelease(item, x, y, 0);
}

// 0x002e2628 Scrollbar::OnUpbuttonRelease
void Scrollbar::OnUpbuttonRelease(Item* item, int32_t x, int32_t y, int32_t press_type) {
    (void)item;
    (void)x;
    (void)y;
    if (press_type != 0) return;
    if (m_first > 0) {
        const int32_t prev = m_first - m_step;
        m_first = prev < 0 ? 0 : prev;
    }
    EmitStartIndex();
    CalcIndicatorPos();
}

// Not a deviation: stock passes press_type 0 explicitly (`mov r12, #0;
// str r12, [sp]`), so every hold repeat steps like a short click, while
// the click that ends a hold carries PRESS_HOLD and is ignored.
// 0x002e266c Scrollbar::OnUpbuttonHold
void Scrollbar::OnUpbuttonHold(Item* item, int32_t x, int32_t y) {
    OnUpbuttonRelease(item, x, y, 0);
}

// 0x002e2688 Scrollbar::OnScorllbarbgPress
void Scrollbar::OnScorllbarbgPress(Item* item, int32_t x, int32_t y, int32_t press_type) {
    (void)item;
    (void)x;
    if (press_type == 0) {
        if (!m_indicator) {
            SCROLLBAR_NULL_LOG("m_Indicatorbutton", "OnScorllbarbgPress", 0x1ed);
        } else {
            const int32_t ind_y = m_indicator->Moveable().GetRelaY();
            if (y < ind_y) {
                m_first = m_visible < m_first ? m_first - m_visible : 0;
            } else if (ind_y + kIndicatorReach < y) {
                const int32_t next = m_visible + m_first;
                const int32_t last = m_count - m_visible;
                m_first = next < last ? next : last;
            }
            EmitStartIndex();
            CalcIndicatorPos();
        }
    }
    m_hold_dir = 0;
}

// 0x002e27a8 Scrollbar::OnIndStopDrag
void Scrollbar::OnIndStopDrag(Item* item, int32_t x, int32_t y) {
    (void)item;
    (void)x;
    m_dragging = false;
    int32_t ry = 0;
    int32_t rh = 0;
    if (!m_indicator) {
        SCROLLBAR_NULL_LOG("m_Indicatorbutton", "OnIndStopDrag", 0x148);
    } else {
        m_indicator->GetRange(0, &ry, 0, &rh);
    }
    if (m_visible >= m_count) return;
    m_first = ScrollIndexFromDrag(y - ry, rh, m_count, m_visible, m_step);
    if (m_free_start && m_first < m_min_start) m_first = m_min_start;
    emit SigStartlistindex(this, m_first, 1);
    CalcIndicatorPos();
}

// 0x002e292c Scrollbar::SetStartIndex
void Scrollbar::SetStartIndex(int32_t index) {
    if (m_free_start) {
        m_first = (index >= 0 && m_visible < m_count) ? index : 0;
    } else {
        m_first = ListScrollTo(index, m_count, m_visible);
    }
    CalcIndicatorPos();
}

// 0x002e298c Scrollbar::OnScrollToUpdate
void Scrollbar::OnScrollToUpdate(int32_t index) {
    if (!m_dragging) SetStartIndex(index);
}

// 0x002e299c Scrollbar::SetRange
void Scrollbar::SetRange(int32_t count, int32_t visible) {
    if (visible > 0 && m_step > 0) visible = (visible / m_step) * m_step;
    if (m_count == count && m_visible == visible) return;
    m_count = count;
    m_visible = visible;
    CalcIndicatorPos();
}

// The same build as the station list's own (0x0016eef4) with the generic
// scene ids.
// 0x002e29fc Scrollbar::CreateDefault
Scrollbar* Scrollbar::CreateDefault() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x10000f8, 0, 0x10000f8, 0x10000f8, 0, no_text, 0, 0);
    IgdtButton* down =
        new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x10000f9, 0, 0x10000f9, 0x10000f9, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100001d, 0, 0x4100001d, 0x10000fa, 0, no_text,
                                      0, 0x4100001d);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x421005e3, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x421005e4, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x421005e5, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    IgdtButton* background = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100344, 0,
                                            static_cast<ButtonBackground*>(track), no_text, 0, 0);
    if (!knob) return 0;
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100343, 0x40100343, up, down, indicator, background, 0, 100, 6);
}

} // namespace STDPlusLogicalControlLibrary
