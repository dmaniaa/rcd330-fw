// Stock source: display/controls/controlparts/igdtbutton.cpp
//
// STDPlusLogicalControlLibrary::IgdtButton: the standard touch button built
// by ControlCreator::CreateButton: a ButtonBackground (state images), text
// items (white, grey when disabled, glow while pressed) and an optional
// dynamic branch/state (dyn id) switched with the button state.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_IGDTBUTTON_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_IGDTBUTTON_H

#include <stdint.h>

#include <vector>

#include "display/controls/controlbase/igdtbuttonbase.h"
#include "display/controls/controlbase/vdynamicbase.h"

namespace STDPlusLogicalControlLibrary {

class ButtonBackground;
class IgdtTextItem;

// DEVIATION: stock keeps the texts in an ItemContainer and dynamic_casts
// each to IgdtTextItem; ours keeps them typed.
typedef std::vector<IgdtTextItem*> TextItemContainer;

class IgdtButton : public IgdtButtonBase {
    Q_OBJECT
public:
    // cursor: the focus frame item (VCursorLogic), NULL from CreateButton.
    IgdtButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id, uint32_t touch_id,
               uint32_t dyn_id, ButtonBackground* background, const TextItemContainer& texts, ItemBase* cursor,
               uint32_t move_id);
    // One text item (or none): the form pages build by hand (station list
    // scrollbar 0x0016eef4, VSelectButtonCtrl 0x002e0394).
    IgdtButton(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t tag, uint32_t visibility_id, uint32_t touch_id,
               uint32_t dyn_id, ButtonBackground* background, IgdtTextItem* text, ItemBase* cursor,
               uint32_t move_id);
    virtual ~IgdtButton();

    // Resizes the background and the touch area.
    virtual void SetSize(int32_t w, int32_t h);
    // 0 normal, 1 pressed, 2 disabled: background state, text glow/colour
    // and the dynamic branch/state all follow.
    virtual void SetState(int state);
    virtual void SetSelected(bool selected);
    // Only a visible, enabled button with a cursor frame takes the RRE
    // cursor.
    virtual bool IsSelectable() const;
    void SetBgStatus(int state);
    void SetText(int idx, uint32_t str_id);
    void SetText(int idx, const char* utf8);
    void SetTextColor(uint32_t normal, uint32_t disabled);
    IgdtTextItem* GetTextItem(int idx) const;
    // Stock slot 0x130 (0x002fdba8, not exported): the focus frame item.
    void SetCursor(ItemBase* cursor) { m_cursor = cursor; }
    // Stock 0x0037a3a8 / 0x0037a6ac + 0x00272230 (SetButtonCenterAligned):
    // dynamic icon/status child centered horizontally on SetSize when enabled.
    void SetIcon(ItemBase* icon);
    void SetCenterAligned(bool aligned) { m_centerAligned = aligned; }
    void AddTextItem(IgdtTextItem* item);
    int GetTextItemCount() const { return (int)m_texts.size(); }
    ButtonBackground* GetBackground() const { return m_background; }
    uint32_t GetTag() const { return m_tag; }
    uint32_t GetDynId() const { return m_dynamic.GetDynId(); }
    // Width delta of text idx's layout (logged when idx is out of range).
    void SetTextMaxWidthOffset(int idx, int16_t offset);

protected:
    // Swaps the background SetBgStatus drives (the old one is kept by
    // whoever built it). Logs and keeps none when the button had none.
    void ChangBg(ButtonBackground* background);
    // Stock 0x002cdbb8 (no decompile export): the button's dynamic node
    // becomes dyn's (stock shares dyn's impl block; ours copies its id,
    // type and index).
    void ShareDynamic(const VDynamicBase& dyn);

private:
    // The shared tail of both constructors (from SetSize on).
    void Init(int32_t w, int32_t h);

    uint32_t m_tag;
    ButtonBackground* m_background;   // +0x9c
    ItemBase* m_cursor;               // +0xa0
    VDynamicBase m_dynamic;           // +0xa4
    TextItemContainer m_texts;        // +0xac
    ItemBase* m_icon;                 // +0xb8 / +0xe0 (0x0037a3a8 / 0x0037a6ac)
    bool m_centerAligned;             // +0xbc / +0xe4 (0x00272230)
    int32_t m_centerOffset;           // +0xc0 / +0xe8
};

} // namespace STDPlusLogicalControlLibrary

#endif
