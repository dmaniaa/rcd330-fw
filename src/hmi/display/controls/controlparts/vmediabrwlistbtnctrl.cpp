// Stock source: display/controls/controlparts/vmediabrwlistbtnctrl.cpp
#include "display/controls/controlparts/vmediabrwlistbtnctrl.h"

#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/list_math.h"
#include "service/osal/osal_api.h"

#define VMEDIABRWLISTBTN_NULL_LOG(what, func, line)                                                     \
    do {                                                                                                \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, \
                   line);                                                                               \
        printlog(3, "ERROR", "display/controls/controlparts/vmediabrwlistbtnctrl.cpp", func, line,      \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);     \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {

// Stock writes the pressed icons' orig x (0x26) in the constructor.
const int32_t kPressedIconOrigX = 0x26;

// Names updatelistbtndisplay logs for a NULL icon, in m_icons order.
const char* const kIconNames[kMediaIconCount] = {"m_ficon_n", "m_ficon_p", "m_ficon_d",
                                                 "m_sicon_n", "m_sicon_p", "m_sicon_d"};

// updatelistbtndisplay's log lines: per layout branch, the six icons (in
// m_icons order) then GetTextItem(0).
const int kLayoutLines[6][kMediaIconCount + 1] = {
    {0x133, 0x138, 0x13d, 0x142, 0x146, 0x14a, 0x151},   // type 0, sub 0
    {0x15d, 0x161, 0x165, 0x169, 0x16e, 0x173, 0x17b},   // type 0, sub 1
    {0x188, 0x18c, 0x190, 0x194, 0x199, 0x19e, 0x1a6},   // type 0, sub 2
    {0x1b9, 0x1be, 0x1c3, 0x1c8, 0x1cd, 0x1d3, 0x1da},   // type 1
    {0x1eb, 0x1f0, 0x1f5, 0x1fa, 0x1ff, 0x204, 0x20b},   // type 2
    {0x21b, 0x21f, 0x223, 0x227, 0x22b, 0x22f, 0x235},   // type 3
};

int LayoutBranch(int type, int sub_type) {
    return type == 0 ? sub_type : type + 2;
}

} // namespace

// 0x00301ff4 VMediaBrwListBtnCtrl::VMediaBrwListBtnCtrl
VMediaBrwListBtnCtrl::VMediaBrwListBtnCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                           uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id,
                                           IgdtTextItem* text, ItemBase* cursor, uint32_t bg_dyn_id,
                                           ButtonBackground* bg, ButtonBackground* narrow_bg,
                                           ItemBase* first_icon_normal, ItemBase* second_icon_normal,
                                           ItemBase* first_icon_pressed, ItemBase* second_icon_pressed,
                                           ItemBase* first_icon_disabled, ItemBase* second_icon_disabled,
                                           ItemBase* line)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, bg, text, cursor, 0),
      m_bg_kind(2),
      m_type(3),
      m_sub_type(3),
      m_second_index(2),
      m_first_index(0x11),
      m_bg_dynamic(bg_dyn_id, VDynamicBase::DYN_NONE),
      m_bg(bg),
      m_narrow_bg(narrow_bg),
      m_line(line),
      m_width_offset(0) {
    m_icons[kMediaFirstIconNormal] = first_icon_normal;
    m_icons[kMediaFirstIconPressed] = first_icon_pressed;
    m_icons[kMediaFirstIconDisabled] = first_icon_disabled;
    m_icons[kMediaSecondIconNormal] = second_icon_normal;
    m_icons[kMediaSecondIconPressed] = second_icon_pressed;
    m_icons[kMediaSecondIconDisabled] = second_icon_disabled;
    // Stock order and log lines: ficon_n, sicon_n, ficon_p, sicon_p,
    // ficon_d, sicon_d.
    static const struct {
        int icon;
        const char* name;
        int line;
    } kInit[kMediaIconCount] = {
        {kMediaFirstIconNormal, "ficon_n", 0x56},   {kMediaSecondIconNormal, "sicon_n", 0x5a},
        {kMediaFirstIconPressed, "ficon_p", 0x5e},  {kMediaSecondIconPressed, "sicon_p", 99},
        {kMediaFirstIconDisabled, "ficon_d", 0x68}, {kMediaSecondIconDisabled, "sicon_d", 0x6c},
    };
    for (int i = 0; i < kMediaIconCount; ++i) {
        ItemBase* icon = m_icons[kInit[i].icon];
        if (!icon) {
            VMEDIABRWLISTBTN_NULL_LOG(kInit[i].name, "VmediaBrwListBtnCtrl", kInit[i].line);
            continue;
        }
        icon->SetParent(this);
        if (kInit[i].icon == kMediaFirstIconPressed || kInit[i].icon == kMediaSecondIconPressed) {
            icon->SetOrigX(kPressedIconOrigX);
        }
    }
}

// 0x0030245c VMediaBrwListBtnCtrl::~VMediaBrwListBtnCtrl
VMediaBrwListBtnCtrl::~VMediaBrwListBtnCtrl() {}

// 0x003024f8 VMediaBrwListBtnCtrl::SetSize
void VMediaBrwListBtnCtrl::SetSize(int32_t w, int32_t h) {
    ItemBase::SetSize(w, h);
    if (m_line) {
        m_line->SetSize(w, m_line->GetHeight());
        m_line->SetVisibility(true);
    }
    ItemBase* item = m_bg ? m_bg->GetItem() : 0;
    if (item) item->SetSize(w, h);
    item = m_narrow_bg ? m_narrow_bg->GetItem() : 0;
    if (item) item->SetSize(w, h);
    SetTouchArea(GetAbsX(), GetAbsY(), w, h);
}

// Stock 0x0030261c (no decompile export).
void VMediaBrwListBtnCtrl::SetState(int state) {
    IgdtButton::SetState(state == 4 ? 0 : state);
}

// Stock inlines IgdtButton::ChangBg (0x002cdb28), its log included.
// 0x00302628 VMediaBrwListBtnCtrl::ChangBg
void VMediaBrwListBtnCtrl::ChangBg(int kind) {
    m_bg_kind = kind;
    m_bg_dynamic.SetDynIndex(kind);
    if (kind == 0) {
        IgdtButton::ChangBg(m_bg);
    } else if (kind == 1) {
        IgdtButton::ChangBg(m_narrow_bg);
    }
}

// Stock 0x00302670 (no decompile export); the setters / getter below are
// vtable slots 0x14c..0x15c.
void VMediaBrwListBtnCtrl::SetRowType(int type) {
    m_type = type;
}

// Stock 0x00302678 (no decompile export).
void VMediaBrwListBtnCtrl::SetSubType(int sub_type) {
    m_sub_type = sub_type;
}

// Stock 0x00302680 (no decompile export).
void VMediaBrwListBtnCtrl::SetSecondIconIndex(int index) {
    m_second_index = index;
}

// Stock 0x00302688 (no decompile export).
void VMediaBrwListBtnCtrl::SetFirstIconIndex(int index) {
    m_first_index = index;
}

// Stock 0x00302690 (no decompile export).
int16_t VMediaBrwListBtnCtrl::GetWidthOffset() const {
    return m_width_offset;
}

// 0x00302698 VMediaBrwListBtnCtrl::SetTextWidthOffset
void VMediaBrwListBtnCtrl::SetTextWidthOffset(int16_t offset) {
    ItemBase::SetVisibility(false);
    SetTextMaxWidthOffset(0, offset);
    ItemBase::SetVisibility(true);
}

// The per-type decisions are MediaBrwListBtnLayoutFor (list_math.cpp);
// this applies them in stock's order: the six icons (move, then index),
// text 0's x, the background, the width offset.
// 0x003026cc VMediaBrwListBtnCtrl::updatelistbtndisplay
void VMediaBrwListBtnCtrl::UpdateListBtnDisplay() {
    const MediaBrwListBtnLayout l = MediaBrwListBtnLayoutFor(m_type, m_sub_type, m_first_index, m_second_index);
    if (!l.valid) return;
    // move_text false: type 0 with another sub type, only the background.
    if (l.move_text) {
        const int* lines = kLayoutLines[LayoutBranch(m_type, m_sub_type)];
        for (int i = 0; i < kMediaIconCount; ++i) {
            ItemBase* icon = m_icons[i];
            if (!icon) {
                VMEDIABRWLISTBTN_NULL_LOG(kIconNames[i], "updatelistbtndisplay", lines[i]);
                continue;
            }
            icon->Moveable().SetPos(l.icons[i].x, l.icons[i].y);
            if (l.icons[i].set_index) icon->SetDynIndex(l.icons[i].index);
        }
        IgdtTextItem* text = GetTextItem(0);
        if (!text) {
            VMEDIABRWLISTBTN_NULL_LOG("IgdtButton::GetTextItem(0)", "updatelistbtndisplay",
                                      lines[kMediaIconCount]);
        } else {
            text->Moveable().SetX(l.text_x);
        }
    }
    ChangBg(l.bg);
    m_width_offset = l.width_offset;
}

} // namespace STDPlusLogicalControlLibrary
