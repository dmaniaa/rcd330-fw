// Stock source: display/controls/controlparts/vkeypadctrl.cpp
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VKEYPADCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VKEYPADCTRL_H

#include <stdint.h>

#include <vector>

#include "display/controls/controlbase/complexcontrol.h"

namespace STDPlusLogicalControlLibrary {

class IgdtButton;
class VSelectButtonCtrl;

struct KeypadKeyDef {
    uint32_t main_char;
    uint32_t long_char;
};

class VKeyPadCtrl : public ComplexControl {
    Q_OBJECT
public:
    enum KeypadType {
        kTypePin = 0,
        kTypeNumber = 1,
        kTypeDialer = 2,
        kTypeMatchSpeller = 3,
        kTypeFreeSpeller = 4
    };

    VKeyPadCtrl(const ItemContainer& key_btns, KeypadType type, VSelectButtonCtrl* shift_btn, IgdtButton* switch_btn);
    virtual ~VKeyPadCtrl();

    void SetKeyDefs(const KeypadKeyDef* defs, size_t count);
    void SetKeyEnabled(uint8_t digit, bool enabled);
    void SetUppercase(bool upper);
    bool IsUppercase() const { return m_uppercase; }
    void SetNumberMode(bool numbers);
    bool IsNumberMode() const { return m_number_mode; }
    void UpdateKeyLabels();

signals:
    void SigKeyClicked(uint32_t ch);

public slots:
    virtual void OnPress(Item* item, int32_t x, int32_t y);
    void OnKeyBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnKeyBtnLongPress(Item* item, int32_t x, int32_t y);
    void OnShiftClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnSwitchBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    int FindKeyIndex(const Item* item) const;

    ItemContainer m_key_btns;
    std::vector<KeypadKeyDef> m_key_defs;
    KeypadType m_type;
    VSelectButtonCtrl* m_shift_btn;
    IgdtButton* m_switch_btn;
    bool m_uppercase;
    bool m_number_mode;
};

} // namespace STDPlusLogicalControlLibrary

#endif
