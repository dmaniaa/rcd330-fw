// Stock source: display/controls/controlbase/complexcontrol.cpp
//
// A control made of child items (pages derive from it). AddChild re-parents
// the child and binds the child's signals to this control's On* slots
// (ItemBase::BindEventReceiver / ButtonBase::BindEventReceiver).
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_COMPLEXCONTROL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_COMPLEXCONTROL_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"
#include "display/controls/controlbase/screentouchable.h"

namespace STDPlusLogicalControlLibrary {

class ComplexControl : public ItemBase, public ScreenTouchable {
    Q_OBJECT
public:
    // Stock 0x002c7efc takes (tag, move_id) and always passes visibility_id = 0
    // to ItemBase so SetVisibility(false) hides by moving move_id to -10000.
    ComplexControl(int32_t x, int32_t y, int32_t w, int32_t h, const ItemContainer& children, uint32_t tag,
                   uint32_t move_id);
    virtual ~ComplexControl();

    virtual void SetSize(int32_t w, int32_t h);
    // DEVIATION: stock takes an Item* and dynamic_casts it to ItemBase.
    void AddChild(ItemBase* child);
    int GetChildCount() const;
    const ItemContainer& GetChildren() const { return m_children; }
    // The first child that takes the touch ends the walk.
    virtual bool IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev);
    // ScreenTouchable: every ScreenTouchable child gets the raw touch.
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    // Cursor selection over the children: selectable / selected when any
    // child is; SetSelected goes to every child.
    virtual bool IsSelectable() const;
    virtual void SetSelected(bool selected);
    virtual bool IsSelected() const;
    // Stock slots 0x9c (0x002c7e94) / 0xa0 (0x002c7ec8): forward to every child.
    virtual void OnStop();
    virtual void OnPause();

public slots:
    // Default handlers do nothing; pages override the ones they use.
    virtual void OnSizeChanged(Item* item);
    virtual void OnVisibilityChanged(Item* item);
    virtual void OnCreate(Item* item);
    virtual void OnFocus(Item* item, bool focus);
    virtual void OnPress(Item* item, int32_t x, int32_t y);
    virtual void OnRelease(Item* item, int32_t x, int32_t y, int32_t press_type);
    virtual void OnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    virtual void OnMove(Item* item, int32_t x, int32_t y);
    virtual void OnHold(Item* item, int32_t x, int32_t y);
    virtual void OnLongPress(Item* item, int32_t x, int32_t y);
    virtual void OnExLongPress(Item* item, int32_t x, int32_t y);
    virtual void OnUltraLongPress(Item* item, int32_t x, int32_t y);
    virtual void OnLeave(Item* item, int32_t x, int32_t y);

private:
    uint32_t m_tag;             // +0x4c
    ItemContainer m_children;   // +0x50
};

} // namespace STDPlusLogicalControlLibrary

#endif
