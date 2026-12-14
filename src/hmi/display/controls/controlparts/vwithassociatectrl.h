// Stock source: display/controls/controlparts/vwithassociatectrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VWITHASSOCIATECTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VWITHASSOCIATECTRL_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class VWithAssociateCtrl : public ComplexControl {
    Q_OBJECT
public:
    VWithAssociateCtrl(int32_t x, int32_t y, int32_t w, int32_t h, ItemBase* main_item, ItemBase* asso_item,
                       uint32_t move_id);
    virtual ~VWithAssociateCtrl();

    void SetCursor(ItemBase* cursor) { m_cursor = cursor; }
    ItemBase* GetMainItem() const { return GetChildCount() > 0 ? GetChildren()[0] : 0; }
    ItemBase* GetAssoItem() const { return GetChildCount() > 1 ? GetChildren()[1] : 0; }

    virtual void SetSize(int32_t w, int32_t h);
    virtual void SetSelected(bool selected);
    virtual bool IsSelected() const;

private:
    ItemBase* m_cursor;
    bool m_selected;
};

} // namespace STDPlusLogicalControlLibrary

#endif
