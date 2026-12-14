// Stock source: display/controls/controlparts/vphonecontactlistbuttonctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPHONECONTACTLISTBUTTONCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VPHONECONTACTLISTBUTTONCTRL_H

#include <stdint.h>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class VPhoneContactListButtonCtrl : public ComplexControl {
    Q_OBJECT
public:
    enum CtrlMode {
        kModeMain = 0,
        kModeWithAsso = 1,
        kModeSub = 2
    };

    VPhoneContactListButtonCtrl(int32_t x, int32_t y, int32_t w, int32_t h, ItemBase* main_item,
                                ItemBase* with_asso_item, ItemBase* sub_item, uint32_t move_id,
                                uint32_t main_or_sub_branch_id, uint32_t main_or_asso_branch_id, ItemBase* cursor);
    virtual ~VPhoneContactListButtonCtrl();

    void SwitchTo(int mode);
    int GetMode() const { return m_ctrl_mode; }
    void SetCursor(ItemBase* cursor) { m_cursor = cursor; }
    ItemBase* GetModeItem(int mode) const;

    virtual void SetSize(int32_t w, int32_t h);
    virtual bool IsSelectable() const;
    virtual void SetSelected(bool selected);
    uint32_t GetTouchId() const;

    void SetText(const char* text0, const char* text1);
    void SetText(const char* text0, uint32_t str_id1);
    void SetIcon(int idx);
    void SetButtoNormal();
    void SetTextColor(uint32_t normal, uint32_t disabled);
    void SetGlowIds(uint32_t text_idx, uint32_t glow_l, uint32_t glow_c, uint32_t glow_r);

signals:
    void SigFocus(Item* item, bool focused);

private:
    uint32_t m_main_or_sub_branch_id;
    uint32_t m_main_or_asso_branch_id;
    int m_ctrl_mode;
    ItemBase* m_cursor;
};

} // namespace STDPlusLogicalControlLibrary

#endif
