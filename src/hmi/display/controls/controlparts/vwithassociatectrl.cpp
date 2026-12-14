// Stock source: display/controls/controlparts/vwithassociatectrl.cpp
#include "display/controls/controlparts/vwithassociatectrl.h"

namespace STDPlusLogicalControlLibrary {

// 0x0031b8dc VWithAssociateCtrl::VWithAssociateCtrl
VWithAssociateCtrl::VWithAssociateCtrl(int32_t x, int32_t y, int32_t w, int32_t h, ItemBase* main_item,
                                       ItemBase* asso_item, uint32_t move_id)
    : ComplexControl(x, y, w, h, ItemContainer(), 0, move_id), m_cursor(0), m_selected(false) {
    if (main_item) AddChild(main_item);
    if (asso_item) AddChild(asso_item);
}

// 0x0031ba10 VWithAssociateCtrl::~VWithAssociateCtrl
VWithAssociateCtrl::~VWithAssociateCtrl() {}

// 0x0031aef8 VWithAssociateCtrl::SetSize
void VWithAssociateCtrl::SetSize(int32_t w, int32_t h) {
    ItemBase::SetSize(w, h);
    ItemBase* main_item = GetMainItem();
    ItemBase* asso_item = GetAssoItem();
    if (!main_item || !asso_item) return;
    main_item->SetSize(w - asso_item->GetWidth(), h);
    asso_item->SetRelX(main_item->GetWidth());
}

// 0x0031b010 VWithAssociateCtrl::SetSelected
void VWithAssociateCtrl::SetSelected(bool selected) {
    m_selected = selected;
    if (!m_cursor) return;
    if (!selected) {
        m_cursor->SetX(-10000);
        return;
    }
    m_cursor->SetX(GetAbsX());
    m_cursor->SetY(GetAbsY());
    m_cursor->SetSize(GetWidth(), GetHeight());
}

// Stock 0x0031aee8 (VWithAssociateCtrl::IsSelected; no decompile export)
bool VWithAssociateCtrl::IsSelected() const {
    return m_selected;
}

} // namespace STDPlusLogicalControlLibrary
