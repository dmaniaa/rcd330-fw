// Stock source: display/controls/controlparts/vcompositetextctrl.cpp
//
// STDPlusLogicalControlLibrary::VCompositeTextCtrl: one logical text shown
// by several IGDT texts (e.g. a preset button's name in its normal, pressed
// and selected looks). Every text setter is applied to all of them; the
// texts become children of the control.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VCOMPOSITETEXTCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VCOMPOSITETEXTCTRL_H

#include <stdint.h>

#include <vector>

#include <QtCore/QString>

#include "display/controls/controlbase/itembase.h"

namespace STDPlusLogicalControlLibrary {

class IgdtTextItem;

// DEVIATION: stock derives from TextItemBase (ctor 0x002f9334), keeps the
// texts (QVector of the text interface) and ids (QVector<int>) in a heap
// m_pImpl_ (+0x70), and overrides nine TextItemBase setters. Ours derives
// from ItemBase like IgdtTextItem and holds std::vectors inline. Apart
// from SetText(const char*, int), the setters below are plain members; they
// must become virtual overrides when TextItemBase is ported.
// TODO(phase3f): the (str id, wchar_t*) and four-argument SetText
// overloads (stock 0x002f77f4 / 0x002f73d8) forward to IgdtTextItem at
// stock 0x002cf624 / 0x002cf668, which call the unported IGDT helpers at
// stock 0x001cc0dc / 0x001cc114. No tuner page reaches them; the first direct
// callers of those helpers are the car and climate pages.
class VCompositeTextCtrl : public ItemBase {
    Q_OBJECT
public:
    // Takes the texts as children. ids: one text id per text (stock logs
    // when the counts differ).
    VCompositeTextCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t move_id,
                       const std::vector<IgdtTextItem*>& texts, const std::vector<int>& ids);
    virtual ~VCompositeTextCtrl();

    void SetDrawColor(uint32_t argb);
    void SetBgColor(uint32_t argb);
    void SetText(uint32_t str_id);
    // tabular: see IgdtTextItem::SetText. Virtual (stock slot 0xb4) because
    // the wchar_t form ends here through the vtable, and VMultiTextCtrl
    // overrides it.
    virtual void SetText(const char* utf8, int tabular = 0);
    void SetText(const QString& text, int tabular);
    void SetText(const wchar_t* text, int tabular);
    void SetGlowIds(uint32_t glow_l, uint32_t glow_c, uint32_t glow_r);
    void ShowGlow(bool show);
    const std::vector<IgdtTextItem*>& GetTextItems() const;
    const std::vector<int>& GetTextIds() const;

private:
    std::vector<IgdtTextItem*> m_texts;   // impl +0x00
    std::vector<int> m_ids;               // impl +0x04
    uint32_t m_draw_color;                // TextItemBase +0x44
    uint32_t m_bg_color;                  // TextItemBase +0x48
    uint32_t m_str_id;                    // TextItemBase +0x4c
};

} // namespace STDPlusLogicalControlLibrary

#endif
