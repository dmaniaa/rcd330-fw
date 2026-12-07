// Stock source: display/controls/controlbase/complexcontrol.cpp
#include "display/controls/controlbase/complexcontrol.h"

#include "service/osal/osal_api.h"

#define COMPLEX_NULL_LOG(func, line)                                                                  \
    do {                                                                                              \
        log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", "*i", func, \
                   line);                                                                             \
        printlog(3, "ERROR", "display/controls/controlbase/complexcontrol.cpp", func, line,           \
                 " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", "*i", func, line);   \
    } while (0)

namespace STDPlusLogicalControlLibrary {

// 0x002c7efc ComplexControl::ComplexControl
ComplexControl::ComplexControl(int32_t x, int32_t y, int32_t w, int32_t h, const ItemContainer& children, uint32_t tag,
                               uint32_t move_id)
    : ItemBase(x, y, w, h, move_id, 0), m_tag(tag), m_children(children) {
    for (ItemContainer::iterator it = m_children.begin(); it != m_children.end(); ++it) {
        if (*it) (*it)->SetParent(this);
    }
}

// No origin tag: stock's destructor is not exported as a separate function.
ComplexControl::~ComplexControl() {}

// TODO(phase3b): stock then calls Item vtable slot +0x48 with (w, h) on every
// child (not identified yet; a plain child SetSize would stretch every page
// child to the page size), so ours only resizes the control itself.
// 0x002c7714 ComplexControl::SetSize
void ComplexControl::SetSize(int32_t w, int32_t h) {
    ItemBase::SetSize(w, h);
}

// 0x002c80d0 ComplexControl::AddChild
void ComplexControl::AddChild(ItemBase* child) {
    if (!child) return;
    m_children.push_back(child);
    child->BindEventReceiver(this);
    child->SetParent(this);
}

// 0x002c7d84 ComplexControl::GetChildCount
int ComplexControl::GetChildCount() const {
    return (int)m_children.size();
}

// 0x002c7c40 ComplexControl::IgdtTouchScreenHandler
bool ComplexControl::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    for (size_t i = 0; i < m_children.size(); ++i) {
        if (m_children[i] && m_children[i]->IgdtTouchScreenHandler(touch_id, ev)) return true;
    }
    return false;
}

// 0x002c7b3c ComplexControl::TouchScreenHandler
void ComplexControl::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    // A copy: a handler may add or remove children.
    const ItemContainer children = m_children;
    for (ItemContainer::const_iterator it = children.begin(); it != children.end(); ++it) {
        ScreenTouchable* touchable = dynamic_cast<ScreenTouchable*>(*it);
        if (touchable) touchable->TouchScreenHandler(x, y, type);
    }
}

// 0x002c77ec ComplexControl::IsSelectable
bool ComplexControl::IsSelectable() const {
    for (ItemContainer::const_iterator it = m_children.begin(); it != m_children.end(); ++it) {
        if (!*it) {
            COMPLEX_NULL_LOG("IsSelectable", 0x62);
            continue;
        }
        if ((*it)->IsSelectable()) return true;
    }
    return false;
}

// 0x002c78ac ComplexControl::SetSelected
void ComplexControl::SetSelected(bool selected) {
    for (ItemContainer::iterator it = m_children.begin(); it != m_children.end(); ++it) {
        if (!*it) {
            COMPLEX_NULL_LOG("SetSelected", 0x7c);
            continue;
        }
        (*it)->SetSelected(selected);
    }
}

// 0x002c7970 ComplexControl::IsSelected
bool ComplexControl::IsSelected() const {
    for (ItemContainer::const_iterator it = m_children.begin(); it != m_children.end(); ++it) {
        if (!*it) {
            COMPLEX_NULL_LOG("IsSelected", 0x91);
            continue;
        }
        if ((*it)->IsSelected()) return true;
    }
    return false;
}

// 0x002c7e94 ComplexControl::OnStop
void ComplexControl::OnStop() {
    for (ItemContainer::iterator it = m_children.begin(); it != m_children.end(); ++it) {
        if (*it) (*it)->OnStop();
    }
}

// 0x002c7ec8 ComplexControl::OnPause
void ComplexControl::OnPause() {
    for (ItemContainer::iterator it = m_children.begin(); it != m_children.end(); ++it) {
        if (*it) (*it)->OnPause();
    }
}

// No origin tag: the default On* slots are empty stubs in stock.
void ComplexControl::OnSizeChanged(Item*) {}
// No origin tag: empty default slot.
void ComplexControl::OnVisibilityChanged(Item*) {}
// No origin tag: empty default slot.
void ComplexControl::OnCreate(Item*) {}
// No origin tag: empty default slot.
void ComplexControl::OnFocus(Item*, bool) {}
// No origin tag: empty default slot.
void ComplexControl::OnPress(Item*, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnRelease(Item*, int32_t, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnClicked(Item*, int32_t, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnMove(Item*, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnHold(Item*, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnLongPress(Item*, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnExLongPress(Item*, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnUltraLongPress(Item*, int32_t, int32_t) {}
// No origin tag: empty default slot.
void ComplexControl::OnLeave(Item*, int32_t, int32_t) {}

} // namespace STDPlusLogicalControlLibrary
