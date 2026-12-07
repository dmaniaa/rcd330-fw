// File name is ours; stock name unknown.
#include "display/controls/controlbase/listcommon.h"

namespace STDPlusLogicalControlLibrary {

// 0x0033763c ListCommon::ListCommon
ListCommon::ListCommon() : ItemBase(0, 0, 0, 0, 0, 0), m_pos(0), m_first_update(true), m_scrollbar_refresh(false) {}

// No origin tag: the body of ListBase::ScrollTo (0x002d1cec) on +0x40..+0x45.
void ListCommon::ScrollTo(int32_t pos) {
    if (m_pos == pos && !m_first_update && !m_scrollbar_refresh) return;
    m_scrollbar_refresh = false;
    m_first_update = false;
    m_pos = pos;
    emit SigScrollToUpdate(pos);
}

} // namespace STDPlusLogicalControlLibrary
