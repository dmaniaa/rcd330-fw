// Stock source: display/igdt/extend/ui_auto_add_line.cpp
//
// The line splitter behind VMultiTextCtrl (its 0x7ec-byte m_pImpl_). It
// splits a UTF-32 text into at most 200 lines, each as wide as one IGDT text
// id, measuring with the IGDT text fit. A line ends at the separator
// character. Otherwise, with word wrap on, it ends after the last space
// before the cut, as long as the word after that space is ASCII. If that
// word is not ASCII, the line ends after its last non-ASCII character
// instead. Portable: no Qt.
#ifndef RCD330_HMI_DISPLAY_IGDT_EXTEND_UI_AUTO_ADD_LINE_H
#define RCD330_HMI_DISPLAY_IGDT_EXTEND_UI_AUTO_ADD_LINE_H

#include <stdint.h>

#include "display/igdt/igdt_text.h"

// Name is ours; stock name unknown.
// DEVIATION: stock calls the IGDT fit (0x00061958) and set_text_wstr
// (0x00061510) directly; ours takes them as function pointers so the host
// tests can fake IGDT. VMultiTextCtrl passes the real wrappers.
class UiAutoAddLine {
public:
    enum { kMaxLines = 200, kLineBuf = 100 };
    typedef int (*FitFn)(unsigned id, IgdtTextFit* fit);
    typedef int (*SetTextFn)(unsigned id, const IgdtWchar* text);

    // One split line (8 bytes at +0x18 + 8 * i).
    struct Line {
        uint16_t width;          // +0 fit width from the line's start
        uint8_t fit;             // +2 wchars that fit from the line's start
        uint8_t len;             // +3 wchars in the line
        const IgdtWchar* start;  // +4
    };

    UiAutoAddLine(FitFn fit, SetTextFn set_text);
    ~UiAutoAddLine();

    // Forgets the lines.
    void Reset();
    // The line separator (count wchars, only the first is compared) and
    // word wrap at break_char.
    void SetSeparators(uint8_t count, const IgdtWchar* seps);
    void SetWordWrap(bool on, IgdtWchar break_char);
    // Splits text (kept by pointer until the next Split) for text id `id`.
    void Split(const IgdtWchar* text, unsigned id);
    uint8_t GetLineCount() const;
    // Offset of line i in the text.
    uint16_t GetLineStart(int i) const;
    // Shows line i in text id `id` ('\n' shown as ' '), with "..." when
    // ellipsis is set and i is the last line.
    void SetLineText(unsigned id, int i, bool ellipsis) const;
    // Name is ours (stock reads the table inline).
    const Line& GetLine(int i) const { return m_lines[i]; }

    // True when the n wchars of word are all printable ASCII (n 0 or a
    // NULL word count as English). Logs the result.
    static bool IsEnglishWord(const IgdtWchar* word, unsigned n);

private:
    void BreakLine(const IgdtWchar* text, const IgdtWchar** next, Line* line, unsigned id);

    FitFn m_fit;
    SetTextFn m_set_text;
    uint8_t m_count;            // +0x00
    uint8_t m_sep_count;        // +0x04
    // DEVIATION: stock keeps a pointer to the caller's array (+0x08, and
    // its last entry at +0x0c). VMultiTextCtrl's ctor passes an array on
    // its own stack, so on the device the separator is whatever that stack
    // slot holds later (STOCK-QUIRK). Ours copies the first entry ('\n').
    IgdtWchar m_sep;
    bool m_wrap;                // +0x10
    IgdtWchar m_break;          // +0x14
    Line m_lines[kMaxLines];    // +0x18
    uint16_t m_starts[kMaxLines];  // +0x658
};

// How VMultiTextCtrl::SetText shows `lines` split lines in `texts` texts:
// texts 0..line_texts-1 get line i (SetLineText); rest_text (-1: none) gets
// the text from its line's start on, whole when there is one line. The
// texts after the filled ones are cleared by the caller
// (VMultiTextCtrl::GetFilledLineCount, 0x002e3058). Name is ours.
struct MultiTextPlan {
    int32_t line_texts;
    int32_t rest_text;
};
MultiTextPlan MultiTextDistribute(int32_t lines, int32_t texts);

#endif
