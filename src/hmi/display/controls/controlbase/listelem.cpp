// Stock source: display/controls/controlbase/listelem.cpp
#include "display/controls/controlbase/listelem.h"

#include "display/controls/list_math.h"
#include "service/osal/osal_api.h"

#define LISTELEM_NULL_LOG(func, line)                                                                  \
    do {                                                                                               \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", "GetItem()", \
                   func, line);                                                                        \
        printlog(3, "ERROR", "display/controls/controlbase/listelem.cpp", func, line,                  \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", "GetItem()", func,    \
                 line);                                                                                \
    } while (0)

namespace STDPlusLogicalControlLibrary {

// 0x002d1fe0 ListElem::ListElem
ListElem::ListElem(ItemBase* item, int32_t type) : ItemBase(0, 0, 0, 0, 0, 0), m_item(item), m_type(type) {}

// 0x002d22f4 ListElem::SetX
void ListElem::SetX(int32_t abs_x) {
    if (!m_item) {
        LISTELEM_NULL_LOG("SetAbsX", 0xa6);
        return;
    }
    m_item->SetX(abs_x);
}

// 0x002d2388 ListElem::SetY
void ListElem::SetY(int32_t abs_y) {
    if (!m_item) {
        LISTELEM_NULL_LOG("SetAbsY", 0xb2);
        return;
    }
    m_item->SetY(abs_y);
}

// No origin tag: stock slot 0x40 (0x002d2474) is not exported.
int32_t ListElem::GetAbsX() const {
    return m_item ? m_item->GetAbsX() : 0;
}

// No origin tag: stock slot 0x44 (0x002d249c) is not exported.
int32_t ListElem::GetAbsY() const {
    return m_item ? m_item->GetAbsY() : 0;
}

// 0x002d24c4 ListElem::SetSize
void ListElem::SetSize(int32_t w, int32_t h) {
    if (!m_item) {
        LISTELEM_NULL_LOG("SetSize", 0xf8);
        return;
    }
    m_item->SetSize(w, h);
}

// No origin tag: stock slot 0x4c (0x002d2558) is not exported.
int32_t ListElem::GetWidth() const {
    return m_item ? m_item->GetWidth() : 0;
}

// No origin tag: stock slot 0x50 (0x002d2580) is not exported.
int32_t ListElem::GetHeight() const {
    return m_item ? m_item->GetHeight() : 0;
}

// No origin tag: stock slot 0x54 (0x002d25a8) is not exported.
bool ListElem::IsSelectable() const {
    return m_item ? m_item->IsSelectable() : false;
}

// 0x002d25d0 ListElem::SetSelected
void ListElem::SetSelected(bool selected) {
    if (!m_item) {
        LISTELEM_NULL_LOG("SetSelected", 0x135);
        return;
    }
    m_item->SetSelected(selected);
}

// No origin tag: stock slot 0x5c (0x002d2668) is not exported.
bool ListElem::IsSelected() const {
    return m_item ? m_item->IsSelected() : false;
}

// No origin tag: stock slot 0x60 (0x002d2690) is not exported.
Item* ListElem::SetParent(Item* parent) {
    return m_item ? m_item->SetParent(parent) : 0;
}

// No origin tag: stock slot 0x64 (0x002d26b8) is not exported.
ItemBase* ListElem::GetParentItem() const {
    return m_item ? m_item->GetParentItem() : 0;
}

// 0x002d206c ListElem::SetVisibility
void ListElem::SetVisibility(bool visible) {
    if (!m_item) {
        LISTELEM_NULL_LOG("SetVisibility", 0x54);
        return;
    }
    m_item->SetVisibility(visible);
}

// 0x002d26e0 ListElem::BindEventReceiver
void ListElem::BindEventReceiver(QObject* receiver) {
    if (!m_item) {
        LISTELEM_NULL_LOG("BindEventReceiver", 0x173);
        return;
    }
    m_item->BindEventReceiver(receiver);
}

// No origin tag: stock slot 0xa8 (0x002d2100) is not exported.
bool ListElem::IsItemVisible() const {
    return m_item ? m_item->IsVisible() : false;
}

// 0x002d212c ListElem::MoveTo
void ListElem::MoveTo(int32_t rel_x, int32_t rel_y) {
    if (!m_item) {
        LISTELEM_NULL_LOG("MoveTo", 0x78);
        return;
    }
    m_item->Moveable().SetPos(rel_x, rel_y);
}

// 0x002d21c4 ListElem::SetRelaX
void ListElem::SetRelaX(int32_t rel_x) {
    if (!m_item) {
        LISTELEM_NULL_LOG("SetX", 0x89);
        return;
    }
    m_item->Moveable().SetX(rel_x);
}

// 0x002d225c ListElem::SetRelaY
void ListElem::SetRelaY(int32_t rel_y) {
    if (!m_item) {
        LISTELEM_NULL_LOG("SetY", 0x9a);
        return;
    }
    m_item->Moveable().SetY(rel_y);
}

// No origin tag: stock slot 0xb8 (0x002d241c) is not exported.
int32_t ListElem::GetRelaX() const {
    return m_item ? m_item->Moveable().GetRelaX() : 0;
}

// No origin tag: stock slot 0xbc (0x002d2448) is not exported.
int32_t ListElem::GetRelaY() const {
    return m_item ? m_item->Moveable().GetRelaY() : 0;
}

// No origin tag: stock slot 0xc0 (0x002d27b0) is not exported.
void ListElem::OnScrollBarDisplayed(bool show) {
    const int32_t w = ListElemScrollbarWidth(m_type, show);
    if (w >= 0) SetSize(w, GetHeight());
}

} // namespace STDPlusLogicalControlLibrary
