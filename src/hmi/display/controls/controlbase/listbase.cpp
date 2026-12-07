// Stock source: display/controls/controlbase/listbase.cpp
#include "display/controls/controlbase/listbase.h"

#include <QtCore/QTimer>

#include "display/controls/controlbase/listcommon.h"
#include "display/controls/controlbase/sliderengine.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "service/osal/osal_api.h"

#define LISTBASE_NULL_LOG(what, func, line)                                                       \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlbase/listbase.cpp", func, line,             \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {
const int kRefreshIntervalMs = 40;
} // namespace

// 0x002d13e0 ListBase::ListBase
ListBase::ListBase(int32_t x, int32_t y, int32_t w, int32_t h, Scrollbar* scrollbar)
    : ComplexControl(x, y, w, h, ItemContainer(), 0, 0),
      m_scrollbar(scrollbar),
      m_slider_engine(0),
      m_list_com(0),
      m_refresh_timer(0),
      m_fixed_lines(0),
      m_fixed(false) {}

// 0x002d17fc ListBase::ListBase
ListBase::ListBase(int32_t x, int32_t y, int32_t w, int32_t h, Scrollbar* scrollbar, SliderEngine* engine)
    : ComplexControl(x, y, w, h, ItemContainer(), 0, 0),
      m_scrollbar(scrollbar),
      m_slider_engine(engine),
      m_list_com(new ListCommon()),
      m_refresh_timer(new QTimer()),
      m_fixed_lines(0),
      m_fixed(false) {
    m_list_com->SetParent(this);
    connect(m_list_com, SIGNAL(SigScrollToUpdate(int32_t)), this, SLOT(OnScrollToUpdate(int32_t)));
    if (!m_slider_engine) {
        LISTBASE_NULL_LOG("m_SliderEngine", "ListBase", 0x4b);
    } else {
        connect(m_list_com, SIGNAL(SigScrollToUpdate(int32_t)), m_slider_engine, SLOT(OnScrollToUpdate(int32_t)));
    }
    if (!m_scrollbar) {
        LISTBASE_NULL_LOG("m_Scrollbar", "ListBase", 0x50);
    } else {
        connect(m_list_com, SIGNAL(SigScrollToUpdate(int32_t)), m_scrollbar, SLOT(OnScrollToUpdate(int32_t)));
    }
    connect(this, SIGNAL(SigDisplayedItemsChanged()), this, SLOT(OnDisplayedItemsChanged()));
    connect(this, SIGNAL(SigUpdateListHeight()), this, SLOT(OnUpdateListHeight()), Qt::DirectConnection);
    connect(m_refresh_timer, SIGNAL(timeout()), this, SLOT(OnRefresh()));
    m_refresh_timer->setInterval(kRefreshIntervalMs);
    SetRefreshTimer(true);
}

// 0x002d154c ListBase::~ListBase
ListBase::~ListBase() {
    SetRefreshTimer(false);
    delete m_slider_engine;
    m_slider_engine = 0;
    delete m_list_com;
    m_list_com = 0;
    delete m_refresh_timer;
    m_refresh_timer = 0;
    // A list that still owns the rotary cursor gives it up.
    VCursorLogic* cursor = VCursorLogic::Instance();
    if (cursor->GetRREOp() == static_cast<RREOperation*>(this)) cursor->TakeRREOp();
}

// 0x002d14c8 ListBase::GetLineNumPerPage
int32_t ListBase::GetLineNumPerPage() const {
    if (GetLineHeight() == 0) return 1;
    return GetHeight() / GetLineHeight();
}

// 0x002d1520 ListBase::SetRefreshTimer
void ListBase::SetRefreshTimer(bool run) {
    if (!m_refresh_timer) return;
    if (run) {
        m_refresh_timer->start();
    } else {
        m_refresh_timer->stop();
    }
}

// 0x002d1cec ListBase::ScrollTo
void ListBase::ScrollTo(int32_t pos) {
    if (!m_list_com) {
        LISTBASE_NULL_LOG("m_pListCom", "ScrollTo", 0x129);
        return;
    }
    m_list_com->ScrollTo(pos);
}

// 0x002d1e74 ListBase::SetScrollBarRefresh
void ListBase::SetScrollBarRefresh(bool refresh) {
    if (!m_list_com) {
        LISTBASE_NULL_LOG("m_pListCom", "SetScrollBarRefresh", 0x1c2);
        return;
    }
    m_list_com->SetScrollBarRefresh(refresh);
}

// No origin tag: stock slot 0x154 (0x002d1f1c) is not exported.
void ListBase::SetFixedLineCount(uint16_t lines, bool fixed) {
    m_fixed_lines = lines;
    m_fixed = fixed;
}

// No origin tag: ours, the shared body of 0x002d1be4 / 0x002d1f28.
void ListBase::SyncRange(bool set_scrollbar_visibility) {
    // The engine's item count is first the displayed items (or the fixed
    // line count), then the list height in lines.
    if (m_slider_engine) {
        m_slider_engine->SetItemCount(m_fixed ? (int32_t)(int16_t)m_fixed_lines : GetDisplayedItemCount());
    }
    int32_t total = GetListEntireHeight();
    const int32_t h = GetHeight();
    if (m_scrollbar) {
        m_scrollbar->SetRange(total, h);
        if (set_scrollbar_visibility) m_scrollbar->SetVisibility(h < total);
    }
    if (!m_slider_engine) return;
    if (m_fixed) total = (int32_t)m_fixed_lines * GetLineHeight();
    const int32_t lh = m_slider_engine->GetLineHeight();
    if (lh == 0) return;
    m_slider_engine->SetItemCount(total / lh);
}

// 0x002d1f28 ListBase::OnUpdateListHeight
void ListBase::OnUpdateListHeight() {
    SyncRange(false);
}

// No origin tag: stock slot 0x160 (0x002d1bc8) is not exported.
void ListBase::OnStartIndexChanged(Item* item, int32_t startIndex) {
    (void)item;
    ScrollTo(startIndex);
}

// 0x002d1be4 ListBase::OnDisplayedItemsChanged
void ListBase::OnDisplayedItemsChanged() {
    SyncRange(true);
}

// No origin tag: stock slot 0x168 (0x002d1be0, empty) is not exported.
void ListBase::OnScrollToUpdate(int32_t startIndex) {
    (void)startIndex;
}

// No origin tag: stock slot 0x16c (0x002d1bb8) is not exported.
void ListBase::OnRefresh() {
    if (m_slider_engine) m_slider_engine->Tick();
}

// No origin tag: stock slot 0x134 (0x002d1dd4) is not exported.
int32_t ListBase::OnSliderPos(int32_t pos) {
    ScrollTo(GetAbsY() - pos);
    emit SigListPosChanged(GetAbsY() - pos);
    return 0;
}

} // namespace STDPlusLogicalControlLibrary
