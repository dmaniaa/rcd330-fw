// Stock source: display/controls/controlparts/vstateiconchangbuttonctr.cpp
#include "display/controls/controlparts/vstateiconchangbuttonctr.h"

namespace STDPlusLogicalControlLibrary {

// 0x003377e8 VStateIconChangButtonCtr::VStateIconChangButtonCtr
VStateIconChangButtonCtr::VStateIconChangButtonCtr(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                                   uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                                   ButtonBackground* background, IgdtTextItem* text,
                                                   ItemBase* cursor, uint32_t move_id, uint32_t state_dyn,
                                                   uint32_t icon0_dyn, uint32_t icon1_dyn)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, background, text, cursor, move_id),
      m_state_dynamic(state_dyn, VDynamicBase::DYN_NONE) {
    m_icons[0] = new VDynamicBase(icon0_dyn, VDynamicBase::DYN_NONE);
    m_icons[1] = new VDynamicBase(icon1_dyn, VDynamicBase::DYN_NONE);
}

// Stock 0x003c4874 (no decompile export).
VStateIconChangButtonCtr::~VStateIconChangButtonCtr() {
    delete m_icons[0];
    delete m_icons[1];
}

// 0x003378fc VStateIconChangButtonCtr::SetStateIcon
void VStateIconChangButtonCtr::SetStateIcon(int state) {
    for (int i = 0; i < 2; ++i) {
        if (m_icons[i] != 0) m_icons[i]->SetDynIndex(i == state ? 0 : -1);
    }
    // DEVIATION: stock reads m_icons[state] unchecked; ours keeps 0 / 1.
    if (state == 0 || state == 1) ShareDynamic(*m_icons[state]);
    m_state_dynamic.SetDynIndex(state);
}

} // namespace STDPlusLogicalControlLibrary
