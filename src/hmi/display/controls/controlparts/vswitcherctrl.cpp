// Stock source: display/controls/controlparts/vswitcherctrl.cpp
#include "display/controls/controlparts/vswitcherctrl.h"

#include "display/controls/list_math.h"
#include "service/osal/osal_api.h"

#define SWITCHER_NULL_LOG(what, func, line)                                                       \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/vswitcherctrl.cpp", func, line,       \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

// 0x002e98e4 VSwitcherCtrl::VSwitcherCtrl
VSwitcherCtrl::VSwitcherCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t touch_id, ItemBase* indicator)
    : IgdtButtonBase(x, y, w, h, 0, 0, touch_id), m_indicator(indicator), m_count(0), m_index(0), m_step(0.0) {
    if (!m_indicator) {
        SWITCHER_NULL_LOG("m_pImpl_->m_pIndicator", "VSwitcherCtrl", 0x51);
    } else {
        m_indicator->SetParent(this);
    }
    SetIndex(0);
}

// 0x002e9654 VSwitcherCtrl::~VSwitcherCtrl
VSwitcherCtrl::~VSwitcherCtrl() {}

// 0x002e96ec VSwitcherCtrl::GetCount
int32_t VSwitcherCtrl::GetCount() const {
    return m_count;
}

// 0x002e9a1c VSwitcherCtrl::GetIndex
int32_t VSwitcherCtrl::GetIndex() const {
    return m_index;
}

// 0x002e9aa0 VSwitcherCtrl::SetCount
void VSwitcherCtrl::SetCount(int32_t iCount) {
    if (iCount == m_count || iCount <= 0) return;
    m_count = iCount;
    if (!m_indicator) {
        SWITCHER_NULL_LOG("m_pImpl_->m_pIndicator", "SetCount", 0x65);
    } else {
        m_step = SwitcherIndicatorStep(GetWidth(), iCount, m_indicator->GetWidth());
    }
    SetIndex(GetIndex());
}

// 0x002e9770 VSwitcherCtrl::SetIndex
void VSwitcherCtrl::SetIndex(int32_t uiIndex) {
    const int32_t index = ClampToCount(uiIndex, m_count);
    if (index != m_index) {
        m_index = index;
        emit SigIndexChanged(index);
    }
    RefreshIndicator();
}

// No origin tag: stock inlines RefreshIndicator into SetIndex (0x002e9770).
void VSwitcherCtrl::RefreshIndicator() {
    const int32_t w = GetWidth();
    if (!m_indicator) {
        SWITCHER_NULL_LOG("m_pIndicator", "RefreshIndicator", 0x33);
        return;
    }
    if (m_count < 1) return;
    m_indicator->Moveable().SetX(SwitcherIndicatorX(m_index, m_count, w, m_step));
}

// No origin tag: stock inlines updateIndex into
// VTunerPresetsBar::OnBankSwitcherClicked (0x002fe5e8).
void VSwitcherCtrl::updateIndex(int32_t abs_x) {
    if (GetWidth() != 0) SetIndex(m_count * (abs_x - GetAbsX()) / GetWidth());
    emit SigIndicatorClicked(GetIndex());
}

} // namespace STDPlusLogicalControlLibrary
