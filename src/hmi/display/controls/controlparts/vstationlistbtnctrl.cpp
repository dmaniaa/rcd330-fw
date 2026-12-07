// Stock source: display/controls/controlparts/vstationlistbtnctrl.cpp
#include "display/controls/controlparts/vstationlistbtnctrl.h"

#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "service/osal/osal_api.h"

#define VSTATIONLISTBTN_NULL_LOG(what, func, line)                                                     \
    do {                                                                                               \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what,      \
                   func, line);                                                                        \
        printlog(3, "ERROR", "display/controls/controlparts/vstationlistbtnctrl.cpp", func, line,      \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);    \
    } while (0)

namespace STDPlusLogicalControlLibrary {

namespace {
// The two row widths and their layouts.
const int32_t kNarrowWidth = 0x2ad;
const int32_t kWideWidth = 0x2f4;
const int32_t kWideShift = 0x47;
const int32_t kNarrowSecondTextX = 0x193;
const int32_t kWideSecondTextX = 0x1da;
// First text x without / with the first icon.
const int32_t kTextXNoIcon = 0x2e;
const int32_t kTextXIcon = 0x5d;
} // namespace

// 0x003057f8 VStationListBtnCtrl::VStationListBtnCtrl
VStationListBtnCtrl::VStationListBtnCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag,
                                         uint32_t visibility_id, uint32_t touch_id, uint32_t dyn_id, uint32_t node_a,
                                         uint32_t node_b, uint32_t icon_state_id, ButtonBackground* background2,
                                         ButtonBackground* background, const uint32_t icon_ids[4],
                                         const TextItemContainer& texts, ItemBase* line, ItemBase* cursor,
                                         uint32_t move_id)
    : IgdtButton(x, y, w, h, tag, visibility_id, touch_id, dyn_id, background, texts, cursor, move_id),
      m_line(line),
      m_node_a(node_a),
      m_node_b(node_b),
      m_icon_state(2),
      m_background1(background),
      m_background2(background2) {
    for (int i = 0; i < 4; ++i) m_icons[i].SetDynId(icon_ids[i]);
    m_icon_state_node.SetDynId(icon_state_id);
    ItemBase* item1 = m_background1 ? m_background1->GetItem() : 0;
    ItemBase* item2 = m_background2 ? m_background2->GetItem() : 0;
    if (item1) item1->SetParent(this);
    if (item2) item2->SetParent(this);
}

// 0x00305af0 VStationListBtnCtrl::~VStationListBtnCtrl
VStationListBtnCtrl::~VStationListBtnCtrl() {}

// 0x00305dd8 VStationListBtnCtrl::SetSize
void VStationListBtnCtrl::SetSize(int32_t w, int32_t h) {
    IgdtButton::SetSize(w, h);
    if (m_line) {
        m_line->SetSize(w, m_line->GetHeight());
        m_line->SetVisibility(true);
    }
    ItemBase* item = m_background1 ? m_background1->GetItem() : 0;
    if (!item) {
        VSTATIONLISTBTN_NULL_LOG("bg_item", "SetSize", 0x93);
    } else {
        item->SetSize(w, h);
    }
    item = m_background2 ? m_background2->GetItem() : 0;
    if (!item) {
        VSTATIONLISTBTN_NULL_LOG("bg_item", "SetSize", 0x99);
    } else {
        item->SetSize(w, h);
    }

    int32_t shift;
    int32_t second_x;
    if (w == kNarrowWidth) {
        shift = 0;
        second_x = kNarrowSecondTextX;
    } else if (w == kWideWidth) {
        shift = kWideShift;
        second_x = kWideSecondTextX;
    } else {
        return;
    }
    IgdtTextItem* text = GetTextItem(0);
    if (!text) {
        VSTATIONLISTBTN_NULL_LOG("pText", "SetSize", w == kNarrowWidth ? 0xa2 : 0xb2);
    } else {
        text->SetWidthDelta((int16_t)shift);
    }
    IgdtTextItem* second = GetTextItem(1);
    if (second) second->SetX(second_x);
    hmi_wrapper_igdt_set_x(m_node_a, (int16_t)shift);
    hmi_wrapper_igdt_set_x(m_node_b, (int16_t)shift);
}

// No origin tag: stock slot 0x148 (0x00306180) is not exported.
void VStationListBtnCtrl::SetIconState(int32_t state) {
    m_icon_state = state;
    m_icon_state_node.SetDynIndex(state);
}

// 0x00305c44 VStationListBtnCtrl::SetFirstIConIndex
void VStationListBtnCtrl::SetFirstIConIndex(int32_t idx) {
    IgdtTextItem* text = GetTextItem(0);
    m_icons[0].SetDynIndex(idx);
    m_icons[1].SetDynIndex(idx);
    if (!text) {
        VSTATIONLISTBTN_NULL_LOG("pText", "SetFirstIConIndex", 0x66);
        return;
    }
    if (idx == -1) {
        SetIconState(0);
        text->SetX(kTextXNoIcon);
        return;
    }
    SetIconState(1);
    text->SetX(kTextXIcon);
}

// Name ours.
// 0x00305d9c VStationListBtnCtrl::SetSecondIconIndex
void VStationListBtnCtrl::SetSecondIconIndex(int32_t idx) {
    m_icons[2].SetDynIndex(idx);
    m_icons[3].SetDynIndex(idx);
}

} // namespace STDPlusLogicalControlLibrary
