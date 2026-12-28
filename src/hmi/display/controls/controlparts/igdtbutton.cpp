// Stock source: display/controls/controlparts/igdtbutton.cpp
#include "display/controls/controlparts/igdtbutton.h"

#include "display/controls/controlbase/vcursorlogic.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "service/osal/osal_api.h"

#define IGDTBUTTON_CHECK_LOG(what, func, line)                                                          \
    do {                                                                                                \
        log_simple("ERROR", " ==== HMI ==== ERROR: The result of %s is false !! (%s ->: %d)", what, func, \
                   line);                                                                               \
        printlog(3, "ERROR", "display/controls/controlparts/igdtbutton.cpp", func, line,                \
                 " ==== HMI ==== ERROR: The result of %s is false !! (%s ->: %d)", what, func, line);   \
    } while (0)

#define IGDTBUTTON_NULL_LOG(what, func, line)                                                        \
    do {                                                                                              \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, \
                   line);                                                                             \
        printlog(3, "ERROR", "display/controls/controlparts/igdtbutton.cpp", func, line,              \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);   \
    } while (0)

namespace STDPlusLogicalControlLibrary {

// 0x002ce510 IgdtButton::IgdtButton
IgdtButton::IgdtButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                       uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background,
                       const TextItemContainer& texts, ItemBase* cursor, uint32_t move_id)
    : IgdtButtonBase(x, y, w, h, 0, 0, touch_id),
      m_tag(tag),
      m_background(background),
      m_cursor(cursor),
      m_dynamic(dyn_id, VDynamicBase::DYN_NONE),
      m_texts(texts),
      m_icon(0),
      m_centerAligned(false),
      m_centerOffset(0) {
    Visibility().SetVisibilityId(visibility_id);
    SetMoveId(move_id);
    if (m_background && m_background->GetItem()) m_background->GetItem()->SetParent(this);
    for (TextItemContainer::iterator it = m_texts.begin(); it != m_texts.end(); ++it) {
        if (*it) (*it)->SetParent(this);
    }
    Init(w, h);
}

// 0x002ce240 IgdtButton::IgdtButton
IgdtButton::IgdtButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id,
                       uint32_t touch_id, uint32_t dyn_id, ButtonBackground* background, IgdtTextItem* text,
                       ItemBase* cursor, uint32_t move_id)
    : IgdtButtonBase(x, y, w, h, 0, 0, touch_id),
      m_tag(tag),
      m_background(background),
      m_cursor(cursor),
      m_dynamic(dyn_id, VDynamicBase::DYN_NONE),
      m_icon(0),
      m_centerAligned(false),
      m_centerOffset(0) {
    Visibility().SetVisibilityId(visibility_id);
    SetMoveId(move_id);
    if (text) m_texts.push_back(text);
    if (m_background && m_background->GetItem()) m_background->GetItem()->SetParent(this);
    for (TextItemContainer::iterator it = m_texts.begin(); it != m_texts.end(); ++it) {
        if (*it) (*it)->SetParent(this);
    }
    Init(w, h);
}

// No origin tag: ours, the common tail of 0x002ce510 / 0x002ce240.
void IgdtButton::Init(int32_t w, int32_t h) {
    SetSize(w, h);
    ButtonBase::SetState(STATE_NORMAL);
    if (m_background) m_background->SetState(STATE_NORMAL);
    m_dynamic.SetDynIndex(0);
    SetSelected(false);
    for (TextItemContainer::iterator it = m_texts.begin(); it != m_texts.end(); ++it) {
        if (*it) (*it)->SetColor(GetTextColor());
    }
}

// No origin tag: stock's destructor is not exported as a separate function.
IgdtButton::~IgdtButton() {
    delete m_icon;
    m_icon = 0;
}

void IgdtButton::SetIcon(ItemBase* icon) {
    if (m_icon == icon) return;
    delete m_icon;
    m_icon = icon;
    if (m_icon) m_icon->SetParent(this);
}

// 0x002cd438 IgdtButton::SetSize
// Also covers 0x0037a2b0 / 0x0037a330 center-aligned icon repositioning.
void IgdtButton::SetSize(int32_t w, int32_t h) {
    ItemBase::SetSize(w, h);
    if (m_background && m_background->GetItem()) m_background->GetItem()->SetSize(w, h);
    SetTouchArea(GetAbsX(), GetAbsY(), w, h);
    if (IsSelected()) SetSelected(true);
    if (m_centerAligned && m_icon) {
        m_icon->SetRelX(m_centerOffset + ((w - m_icon->GetWidth()) >> 1));
    }
}

// No origin tag: stock slot 0x54 (0x002cd3e8) is not exported.
bool IgdtButton::IsSelectable() const {
    return m_cursor != 0 && IsVisible() && !IsDisabled();
}

// 0x002cd50c IgdtButton::SetState
void IgdtButton::SetState(int state) {
    ButtonBase::SetState(state);
    if (IsSelected() && state == STATE_DISABLED) VCursorLogic::Instance()->ClearCursor(true);
    if (m_background) m_background->SetState(state);
    for (TextItemContainer::iterator it = m_texts.begin(); it != m_texts.end(); ++it) {
        if (!*it) {
            IGDTBUTTON_CHECK_LOG("txt", "SetState", 0x134);
            break;
        }
        (*it)->ShowGlow(state == STATE_PRESSED);
        (*it)->SetColor(state == STATE_DISABLED ? GetDisabledTextColor() : GetTextColor());
    }
    m_dynamic.SetDynIndex(state);
    if (state == STATE_DISABLED && IsSelected()) SetSelected(false);
}

// STOCK-QUIRK: the cursor's x is corrected by the parent's displacement,
// its y is not. DEVIATION: stock logs "m_Cursor == NULL" for every button
// built without a cursor (all of CreateButton's); ours stays silent.
// 0x002cd8fc IgdtButton::SetSelected
void IgdtButton::SetSelected(bool selected) {
    ButtonBase::SetSelected(selected);
    if (m_cursor) {
        if (!selected) {
            m_cursor->SetRelX(-10000);
        } else {
            const ItemBase* parent = GetParentItem();
            m_cursor->SetX(GetAbsX() - (parent ? parent->GetDisplacementX() : 0));
            m_cursor->SetY(GetAbsY());
            m_cursor->SetSize(GetWidth(), GetHeight());
        }
    }
    emit SigFocus(this, selected);
}

// 0x002cda98 IgdtButton::SetBgStatus
void IgdtButton::SetBgStatus(int state) {
    if (!m_background) {
        IGDTBUTTON_CHECK_LOG("m_pBackground", "SetBgStatus", 0x1de);
        return;
    }
    m_background->SetState(state);
}

// STOCK-QUIRK: the check is on the current background, not the new one, so
// a button built without one never gets one.
// Stock 0x002cdb28 (no decompile export).
void IgdtButton::ChangBg(ButtonBackground* background) {
    if (!m_background) {
        IGDTBUTTON_NULL_LOG("m_Bg", "ChangBg", 0x1f2);
        return;
    }
    m_background = background;
}

// Text idx's width delta (IgdtTextItem::SetWidthDelta, stock slot 0x100).
// 0x002cde9c IgdtButton::SetTextMaxWidthOffset
void IgdtButton::SetTextMaxWidthOffset(int idx, int16_t offset) {
    if ((size_t)idx >= m_texts.size()) {
        IGDTBUTTON_CHECK_LOG("(size_t)idx < m_TextItems.size()", "SetTextMaxWidthOffset", 0x265);
        return;
    }
    IgdtTextItem* text = m_texts[idx];
    if (!text) {
        IGDTBUTTON_NULL_LOG("textitem", "SetTextMaxWidthOffset", 0x268);
        return;
    }
    text->SetWidthDelta(offset);
}

// 0x002cdbcc IgdtButton::SetText
void IgdtButton::SetText(int idx, uint32_t str_id) {
    IgdtTextItem* t = GetTextItem(idx);
    if (t) t->SetText(str_id);
}

// No origin tag: stock's other SetText overloads take a QString (at VAs
// 2cdcbc and 2cddb0); ours takes UTF-8.
void IgdtButton::SetText(int idx, const char* utf8) {
    IgdtTextItem* t = GetTextItem(idx);
    if (t) t->SetText(utf8);
}

// 0x002cdf9c IgdtButton::SetTextColor
void IgdtButton::SetTextColor(uint32_t normal, uint32_t disabled) {
    SetTextColors(normal, disabled);
    for (TextItemContainer::iterator it = m_texts.begin(); it != m_texts.end(); ++it) {
        if (*it) (*it)->SetColor(GetState() == STATE_DISABLED ? GetDisabledTextColor() : GetTextColor());
    }
}

// 0x002ce0ac IgdtButton::GetTextItem
IgdtTextItem* IgdtButton::GetTextItem(int idx) const {
    if (idx < 0 || (size_t)idx >= m_texts.size()) {
        IGDTBUTTON_CHECK_LOG("((size_t)idx < m_TextItems.size())", "GetTextItem", 0x2a9);
        return 0;
    }
    return m_texts[idx];
}

// 0x002ce164 IgdtButton::AddTextItem
void IgdtButton::AddTextItem(IgdtTextItem* item) {
    m_texts.push_back(item);
    if (item) item->SetParent(this);
}

// Stock 0x002cdbb8 (no decompile export).
void IgdtButton::ShareDynamic(const VDynamicBase& dyn) {
    m_dynamic.SetDynType(dyn.GetDynType());
    m_dynamic.SetDynId(dyn.GetDynId());
    m_dynamic.SetDynIndex(dyn.GetDynIndex());
}

} // namespace STDPlusLogicalControlLibrary
