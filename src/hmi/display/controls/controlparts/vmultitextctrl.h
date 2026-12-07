// Stock source: display/controls/controlparts/vmultitextctrl.cpp
//
// STDPlusLogicalControlLibrary::VMultiTextCtrl: a VCompositeTextCtrl whose
// texts are the lines of one wrapped text. SetText splits the string to the
// width of the first text (UiAutoAddLine) and shows line i in text i. When
// there are more lines than texts, the last text gets the rest of the
// string. Unused texts are cleared.
#ifndef RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VMULTITEXTCTRL_H
#define RCD330_HMI_DISPLAY_CONTROLS_CONTROLPARTS_VMULTITEXTCTRL_H

#include <stdint.h>

#include <vector>

#include "display/controls/controlparts/vcompositetextctrl.h"
#include "display/igdt/extend/ui_auto_add_line.h"

namespace STDPlusLogicalControlLibrary {

class VMultiTextCtrl : public VCompositeTextCtrl {
    Q_OBJECT
public:
    // As VCompositeTextCtrl. Lines break at '\n' and wrap at spaces.
    VMultiTextCtrl(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t move_id,
                   const std::vector<IgdtTextItem*>& texts, const std::vector<int>& ids);
    virtual ~VMultiTextCtrl();

    // Stock slots 0xb8 / 0xbc (0x002e2fc4 / 0x002e2fd0) are thunks to the
    // composite's wchar_t / QString overloads, so they get no origin tag.
    using VCompositeTextCtrl::SetText;
    virtual void SetText(const char* utf8, int tabular = 0);
    // Lines of the last SetText (0 before the first).
    int32_t GetMaxLineCount() const;
    // Texts that show a line: the line count, at most the text count.
    int32_t GetFilledLineCount() const;

private:
    // DEVIATION: stock keeps the splitter on the heap (m_pImpl_, +0x74) and
    // logs when it is NULL; ours holds it inline, so there is no NULL case.
    UiAutoAddLine m_lines;
    int32_t m_line_count;   // stock: m_pImpl_ +0x7e8
};

} // namespace STDPlusLogicalControlLibrary

#endif
