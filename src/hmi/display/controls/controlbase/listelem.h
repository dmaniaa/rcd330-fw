// Stock source: display/controls/controlbase/listelem.cpp
//
// STDPlusLogicalControlLibrary::ListElem: one row of a StaticList. Wraps an
// item (a button, a composite, a text) and forwards the ItemBase geometry,
// selection, parent, visibility and receiver slots to it; adds the row's
// element type, which decides its width with / without the list scrollbar
// (OnScrollBarDisplayed) and how StaticList lays the row out.
//
// Threading: VDisplayTask thread only.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_LISTELEM_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLBASE_LISTELEM_H

#include <stdint.h>

#include "display/controls/controlbase/itembase.h"

namespace STDPlusLogicalControlLibrary {

class ListElem : public ItemBase {
    Q_OBJECT
public:
    // Does not take ownership of item (StaticList owns both).
    ListElem(ItemBase* item, int32_t type);

    ItemBase* GetItem() const { return m_item; }

    // Forwarded to the item (absent item: logged, or 0 for getters).
    virtual void SetX(int32_t abs_x);
    virtual void SetY(int32_t abs_y);
    virtual int32_t GetAbsX() const;
    virtual int32_t GetAbsY() const;
    virtual void SetSize(int32_t w, int32_t h);
    virtual int32_t GetWidth() const;
    virtual int32_t GetHeight() const;
    virtual bool IsSelectable() const;
    virtual void SetSelected(bool selected);
    virtual bool IsSelected() const;
    virtual Item* SetParent(Item* parent);
    virtual ItemBase* GetParentItem() const;
    virtual void SetVisibility(bool visible);
    virtual void BindEventReceiver(QObject* receiver);

    // Stock slots 0xa4..0xbc. Names ours except MoveTo; SetRelaX/SetRelaY
    // log as "SetX" / "SetY".
    virtual int32_t GetType() const { return m_type; }
    virtual bool IsItemVisible() const;
    virtual void MoveTo(int32_t rel_x, int32_t rel_y);
    virtual void SetRelaX(int32_t rel_x);
    virtual void SetRelaY(int32_t rel_y);
    virtual int32_t GetRelaX() const;
    virtual int32_t GetRelaY() const;

public slots:
    // Narrows / widens the row for the list scrollbar (per type).
    void OnScrollBarDisplayed(bool show);

private:
    ItemBase* m_item;   // +0x44
    int32_t m_type;     // +0x48
};

} // namespace STDPlusLogicalControlLibrary

#endif
