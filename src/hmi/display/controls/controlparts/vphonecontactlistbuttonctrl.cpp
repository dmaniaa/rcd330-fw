// Stock source: display/controls/controlparts/vphonecontactlistbuttonctrl.cpp
#include "display/controls/controlparts/vphonecontactlistbuttonctrl.h"

#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

namespace STDPlusLogicalControlLibrary {

namespace {

IgdtButton* PrimaryButton(ItemBase* item) {
    if (!item) return 0;
    if (IgdtButton* btn = dynamic_cast<IgdtButton*>(item)) return btn;
    if (ComplexControl* cc = dynamic_cast<ComplexControl*>(item)) {
        if (cc->GetChildCount() > 0) return dynamic_cast<IgdtButton*>(cc->GetChildren()[0]);
    }
    return 0;
}

} // namespace

// 0x002fb178 VPhoneContactListButtonCtrl::VPhoneContactListButtonCtrl
VPhoneContactListButtonCtrl::VPhoneContactListButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h,
                                                         ItemBase* main_item, ItemBase* with_asso_item,
                                                         ItemBase* sub_item, uint32_t move_id,
                                                         uint32_t main_or_sub_branch_id,
                                                         uint32_t main_or_asso_branch_id, ItemBase* cursor)
    : ComplexControl(x, y, w, h, ItemContainer(), 0, move_id),
      m_main_or_sub_branch_id(main_or_sub_branch_id),
      m_main_or_asso_branch_id(main_or_asso_branch_id),
      m_ctrl_mode(kModeMain),
      m_cursor(cursor) {
    if (main_item) AddChild(main_item);
    if (with_asso_item) AddChild(with_asso_item);
    if (sub_item) AddChild(sub_item);
    SwitchTo(kModeMain);
}

VPhoneContactListButtonCtrl::~VPhoneContactListButtonCtrl() {}

ItemBase* VPhoneContactListButtonCtrl::GetModeItem(int mode) const {
    if (mode < 0 || mode >= GetChildCount()) return 0;
    return GetChildren()[mode];
}

// 0x002fb120 VPhoneContactListButtonCtrl::SwitchTo
void VPhoneContactListButtonCtrl::SwitchTo(int mode) {
    m_ctrl_mode = mode;
    if (mode == kModeSub) {
        if (m_main_or_sub_branch_id) hmi_wrapper_igdt_set_branch(m_main_or_sub_branch_id, 1);
    } else if (mode == kModeMain || mode == kModeWithAsso) {
        if (m_main_or_sub_branch_id) hmi_wrapper_igdt_set_branch(m_main_or_sub_branch_id, 0);
        if (m_main_or_asso_branch_id) hmi_wrapper_igdt_set_branch(m_main_or_asso_branch_id, static_cast<uint16_t>(mode));
    }
}

// 0x002fac6c VPhoneContactListButtonCtrl::SetSize
void VPhoneContactListButtonCtrl::SetSize(int32_t w, int32_t h) {
    ItemBase::SetSize(w, h);
    if (ItemBase* m = GetModeItem(kModeMain)) m->SetSize(w, h);
    if (ItemBase* a = GetModeItem(kModeWithAsso)) a->SetSize(w, h);
    if (ItemBase* s = GetModeItem(kModeSub)) s->SetSize(w - 32, h);
    if (IsSelected()) SetSelected(true);
}

// Stock 0x002faeac (VPhoneContactListButtonCtrl::IsSelectable; no decompile export)
bool VPhoneContactListButtonCtrl::IsSelectable() const {
    return m_cursor != 0 && IsVisible();
}

// 0x002faebc VPhoneContactListButtonCtrl::SetSelected
void VPhoneContactListButtonCtrl::SetSelected(bool selected) {
    ComplexControl::SetSelected(selected);
    if (m_cursor) {
        if (!selected) {
            m_cursor->SetX(-10000);
        } else if (ItemBase* cur = GetModeItem(m_ctrl_mode)) {
            m_cursor->SetX(cur->GetAbsX());
            m_cursor->SetY(cur->GetAbsY());
            m_cursor->SetSize(cur->GetWidth(), cur->GetHeight());
        }
    }
    emit SigFocus(this, selected);
}

// 0x002fb0d0 VPhoneContactListButtonCtrl::GetTouchId
uint32_t VPhoneContactListButtonCtrl::GetTouchId() const {
    IgdtButton* btn = PrimaryButton(GetModeItem(m_ctrl_mode));
    return btn ? btn->GetTouchId() : 0;
}

// 0x002fb280 VPhoneContactListButtonCtrl::SetText
void VPhoneContactListButtonCtrl::SetText(const char* text0, const char* text1) {
    IgdtButton* btn = PrimaryButton(GetModeItem(m_ctrl_mode));
    if (!btn) return;
    if (text0) btn->SetText(0, text0);
    if (text1) btn->SetText(1, text1);
}

// 0x002fb55c VPhoneContactListButtonCtrl::SetText
void VPhoneContactListButtonCtrl::SetText(const char* text0, uint32_t str_id1) {
    IgdtButton* btn = PrimaryButton(GetModeItem(kModeMain));
    if (!btn) return;
    if (text0) btn->SetText(0, text0);
    btn->SetText(1, str_id1);
}

// 0x002fb654 VPhoneContactListButtonCtrl::SetIcon
void VPhoneContactListButtonCtrl::SetIcon(int idx) {
    for (int mode = kModeWithAsso; mode <= kModeSub; ++mode) {
        if (VSelectButtonCtrl* sb = dynamic_cast<VSelectButtonCtrl*>(PrimaryButton(GetModeItem(mode)))) {
            sb->SetSelectIndex(idx);
        }
    }
}

// 0x002fb848 VPhoneContactListButtonCtrl::SetButtoNormal
void VPhoneContactListButtonCtrl::SetButtoNormal() {
    for (int mode = kModeWithAsso; mode <= kModeSub; ++mode) {
        ItemBase* item = GetModeItem(mode);
        if (IgdtButton* btn = dynamic_cast<IgdtButton*>(item)) {
            btn->SetState(0);
        } else if (ComplexControl* cc = dynamic_cast<ComplexControl*>(item)) {
            for (int i = 0; i < cc->GetChildCount(); ++i) {
                if (IgdtButton* sub = dynamic_cast<IgdtButton*>(cc->GetChildren()[i])) sub->SetState(0);
            }
        }
    }
}

// 0x002fbcdc VPhoneContactListButtonCtrl::SetTextColor
void VPhoneContactListButtonCtrl::SetTextColor(uint32_t normal, uint32_t disabled) {
    for (int mode = 0; mode < 3; ++mode) {
        if (IgdtButton* btn = PrimaryButton(GetModeItem(mode))) btn->SetTextColor(normal, disabled);
    }
}

// 0x002fc054 VPhoneContactListButtonCtrl::SetGlowIds
void VPhoneContactListButtonCtrl::SetGlowIds(uint32_t text_idx, uint32_t glow_l, uint32_t glow_c, uint32_t glow_r) {
    for (int mode = 0; mode < 3; ++mode) {
        if (IgdtButton* btn = PrimaryButton(GetModeItem(mode))) {
            if (IgdtTextItem* txt = btn->GetTextItem(static_cast<int>(text_idx))) {
                txt->SetGlowIds(glow_l, glow_c, glow_r);
            }
        }
    }
}

} // namespace STDPlusLogicalControlLibrary
