// Stock source: display/controls/controlparts/vdropdownctrl.cpp
#include "display/controls/controlparts/vdropdownctrl.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/controls/list_math.h"
#include "display/igdt/igdt_touch.h"
#include "service/osal/osal_api.h"

#define DROPDOWN_NULL_LOG(what, func, line)                                                       \
    do {                                                                                          \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, \
                   func, line);                                                                   \
        printlog(3, "ERROR", "display/controls/controlparts/vdropdownctrl.cpp", func, line,       \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,      \
                 line);                                                                           \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {

// Row and button geometry of SetDropDownType: list x, extra-item width,
// row width, button width (region mode 2 only); row and button height.
const int32_t kRowH = 0x47;
const int32_t kListX[2] = {0x16c, 0x191};
const int32_t kUserW[2] = {0x13e, 0x162};
const int32_t kRowW[2] = {0x154, 0x178};
const int32_t kButtonW[2] = {0x2ad, 0x2f6};
// y of row 0 (GetActivedItem_PosY, the button in ShowDropDown).
const int32_t kRowY0 = 0x3f;

VSelectButtonCtrl* Row(StaticList* list, int32_t i) {
    return dynamic_cast<VSelectButtonCtrl*>(list->GetItem(i));
}

} // namespace

// 0x002df1a0 VDropdownCtrl::VDropdownCtrl
VDropdownCtrl::VDropdownCtrl(int32_t count, StaticList* list, uint32_t visibility_id, uint32_t touch_id,
                             ItemBase* background, ItemBase* button)
    : ComplexControl(0, 0, 0, 0, ItemContainer(), 0, 0),
      m_list(list),
      m_count(count),
      m_touch_id(touch_id),
      m_background(background),
      m_type(0),
      m_rows(count),
      m_button(button),
      m_index(0),
      m_bg_rows(6),
      m_row_h(0x44),
      m_bg_w0(0x184),
      m_bg_w1(0x1a8),
      m_bg_h(0x1ca) {
    Visibility().SetVisibilityId(visibility_id);
    // AddChild ignores NULL (0x002c80d0), as in stock.
    AddChild(m_background);
    AddChild(m_list);
    for (int32_t i = 0; i < m_rows; ++i) {
        if (!m_list) {
            DROPDOWN_NULL_LOG("m_static_list", "VDropdownCtrl", 0x50);
            continue;
        }
        VSelectButtonCtrl* row = Row(m_list, i);
        if (!row) {
            DROPDOWN_NULL_LOG("pTemp", "VDropdownCtrl", 0x53);
        } else {
            row->SetSelectIndex(0);
        }
    }
    connect(this, SIGNAL(SigShowDropDown(bool, int32_t, bool)), this, SLOT(OnShowDropDown(bool, int32_t, bool)));
}

// 0x002df460 VDropdownCtrl::~VDropdownCtrl
VDropdownCtrl::~VDropdownCtrl() {}

// 0x002dfe68 VDropdownCtrl::SetDropDownVisibility
void VDropdownCtrl::SetDropDownVisibility(bool visible) {
    SetVisibility(visible);
}

// STOCK-QUIRK: in the wide layout the row-width loop only runs while the
// previous lookup succeeded: with fewer than two rows (or a failed lookup in
// the first loop) it logs "pTemp" for every row and resizes none, and after
// a failed lookup the remaining rows are skipped the same way.
// 0x002df5a4 VDropdownCtrl::SetDropDownType
void VDropdownCtrl::SetDropDownType(int32_t type) {
    m_type = type;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const int t = type == 0 ? 0 : 1;
    if (!m_list) {
        DROPDOWN_NULL_LOG("m_static_list", "SetDropDownType", t == 0 ? 0x7e : 0xa4);
    } else {
        m_list->SetX(kListX[t]);
        VSelectButtonCtrl* prev = 0;
        for (int32_t i = 1; i < m_rows; ++i) {
            prev = Row(m_list, i);
            if (!prev) {
                DROPDOWN_NULL_LOG("pTemp", "SetDropDownType", t == 0 ? 0x85 : 0xaa);
                continue;
            }
            ItemBase* user = prev->GetUserItem();
            if (user) user->SetSize(kUserW[t], user->GetHeight());
        }
        for (int32_t i = 0; i < m_rows; ++i) {
            if (t == 0) {
                VSelectButtonCtrl* row = Row(m_list, i);
                if (!row) {
                    DROPDOWN_NULL_LOG("pTemp", "SetDropDownType", 0x92);
                } else {
                    row->SetSize(kRowW[0], kRowH);
                }
            } else if (!prev) {
                DROPDOWN_NULL_LOG("pTemp", "SetDropDownType", 0xb6);
            } else {
                prev = Row(m_list, i);
                if (!prev) {
                    DROPDOWN_NULL_LOG("pTemp", "SetDropDownType", 0xb9);
                } else {
                    prev->SetSize(kRowW[1], kRowH);
                }
            }
        }
    }
    if (region == 2) {
        if (m_button) {
            m_button->SetSize(kButtonW[t], kRowH);
        } else {
            DROPDOWN_NULL_LOG("m_button", "SetDropDownType", t == 0 ? 0x9b : 0xc3);
        }
    }
    UpdateBg();
}

// 0x002dfb3c VDropdownCtrl::GetActivedItem_PosY
int32_t VDropdownCtrl::GetActivedItem_PosY(int32_t index) const {
    int32_t rows = index;
    for (int32_t i = 0; i < index; ++i) {
        if (!m_list) {
            DROPDOWN_NULL_LOG("m_static_list", "GetActivedItem_PosY", 0xd7);
            continue;
        }
        // DEVIATION: stock does not NULL-check the row; ours counts a
        // missing row as visible.
        const ItemBase* row = m_list->GetItem(i);
        if (row && !row->IsVisible()) --rows;
    }
    return m_row_h * rows + kRowY0;
}

// 0x002dfc24 VDropdownCtrl::SetActive
void VDropdownCtrl::SetActive(int32_t index) {
    if (!m_list) {
        DROPDOWN_NULL_LOG("m_static_list", "SetActive", 0xe5);
    } else {
        for (int32_t i = 0; i < m_list->GetItemOriginalNum(); ++i) {
            VSelectButtonCtrl* row = Row(m_list, i);
            if (!row) {
                DROPDOWN_NULL_LOG("sb", "SetActive", 0xeb);
            } else {
                row->SetSelectIndex(0);
            }
        }
        VSelectButtonCtrl* row = Row(m_list, index);
        if (!row) {
            DROPDOWN_NULL_LOG("sb", "SetActive", 0xef);
        } else {
            row->SetSelectIndex(1);
        }
        m_list->SetCursorStartIndex(index);
    }
    if (IsVisible()) ShowDropDown(true, m_index, true);
}

// STOCK-QUIRK: the scroll is clamped to "page height - rows height", which
// is negative when all rows fit, so the list is scrolled to a non-negative
// position at most.
// 0x002dfe7c VDropdownCtrl::ShowDropDown
void VDropdownCtrl::ShowDropDown(bool show, int32_t index, bool anim) {
    m_index = index;
    const int32_t h = m_row_h;
    if (anim) {
        if (!show) {
            if (!m_list) {
                DROPDOWN_NULL_LOG("m_static_list", "ShowDropDown", 0x117);
            } else {
                m_list->ResetClickedIndex();
                m_list->ClearCursor();
            }
        } else if (m_count >= 1) {
            if (!m_list) {
                DROPDOWN_NULL_LOG("m_static_list", "ShowDropDown", 0x125);
            } else {
                int32_t start = m_list->GetCursorStartIndex();
                if (start == -1) start = 0;
                const int32_t off = DropdownScrollOffset(index, h, m_list->GetItemY(start),
                                                         m_list->GetLineNumPerPage() * m_list->GetLineHeight(),
                                                         m_list->GetDisplayedItemCount() * m_row_h);
                if (index != -1) {
                    m_list->ScrollTo(-off);
                    if (m_button) m_button->SetY(index * h + kRowY0);
                }
            }
        }
    }
    SetVisibility(show);
}

// 0x002e0244 VDropdownCtrl::ShowItem
void VDropdownCtrl::ShowItem(int32_t index, bool show) {
    if (!m_list) {
        DROPDOWN_NULL_LOG("m_static_list", "ShowItem", show ? 0x1a9 : 0x1a4);
        DROPDOWN_NULL_LOG("m_static_list", "ShowItem", 0x1af);
    } else {
        if (show) {
            m_list->RestoreItem(index, true);
        } else {
            m_list->RemoveItem(index, true);
        }
        m_count = m_list->GetDisplayedItemCount();
    }
    UpdateBg();
}

// A press in the drop-down's own touch area closes it. STOCK-QUIRK: the
// children see the touch first and their answer is ignored.
// 0x002e0088 VDropdownCtrl::IgdtTouchScreenHandler
bool VDropdownCtrl::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    ComplexControl::IgdtTouchScreenHandler(touch_id, ev);
    if (m_touch_id != touch_id || !ev || ev->type != 3) return false;
    VCursorLogic::Instance()->ClearCursor(true);
    emit SigShowDropDown(false, 0, true);
    return true;
}

// No origin tag: stock slot 0x104 (0x002df590) is not exported.
void VDropdownCtrl::OnShowDropDown(bool visible, int32_t index, bool bMoveable) {
    ShowDropDown(visible, index, bMoveable);
}

// The background grows by a row height per row above six.
// 0x002e0140 VDropdownCtrl::UpdateBg
void VDropdownCtrl::UpdateBg() {
    if (!m_background) {
        DROPDOWN_NULL_LOG("m_background", "UpdateBg", m_type == 0 ? 0x18c : 0x193);
        return;
    }
    m_background->SetSize(m_type == 0 ? m_bg_w0 : m_bg_w1, m_row_h * (m_count - m_bg_rows) + m_bg_h);
}

} // namespace STDPlusLogicalControlLibrary
