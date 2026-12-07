// Stock source: display/igdt/extend/ui_auto_add_line.cpp
#include "display/igdt/extend/ui_auto_add_line.h"

#include <string.h>

#ifndef HMI_HOST_TEST
#include "service/osal/osal_api.h"
#endif

namespace {

bool IsPrintableAscii(IgdtWchar c) {
    return c - 0x20u < 0x5fu;
}

} // namespace

// 0x00286334 UiAutoAddLine::UiAutoAddLine
UiAutoAddLine::UiAutoAddLine(FitFn fit, SetTextFn set_text)
    : m_fit(fit), m_set_text(set_text), m_count(0), m_sep_count(0), m_sep(0), m_wrap(false), m_break(0) {
    Reset();
}

// 0x002863c0 UiAutoAddLine::~UiAutoAddLine
UiAutoAddLine::~UiAutoAddLine() {}

// 0x002863c4 UiAutoAddLine::Reset
void UiAutoAddLine::Reset() {
    memset(m_lines, 0, sizeof(m_lines));
    memset(m_starts, 0, sizeof(m_starts));
    m_count = 0;
}

// 0x002863fc UiAutoAddLine::SetSeparators
void UiAutoAddLine::SetSeparators(uint8_t count, const IgdtWchar* seps) {
    m_sep_count = count;
    m_sep = seps ? seps[0] : 0;
}

// 0x00286414 UiAutoAddLine::SetWordWrap
void UiAutoAddLine::SetWordWrap(bool on, IgdtWchar break_char) {
    m_wrap = on;
    m_break = break_char;
}

// 0x00286500 UiAutoAddLine::GetLineCount
uint8_t UiAutoAddLine::GetLineCount() const {
    return m_count;
}

// 0x00286514 UiAutoAddLine::GetLineStart
uint16_t UiAutoAddLine::GetLineStart(int i) const {
    return m_starts[i];
}

// 0x00286524 UiAutoAddLine::IsEnglishWord
bool UiAutoAddLine::IsEnglishWord(const IgdtWchar* word, unsigned n) {
    bool english = true;
    if (word && n != 0) {
        for (unsigned i = 0; i < n; ++i) {
            if (!IsPrintableAscii(word[i])) {
#ifndef HMI_HOST_TEST
                log_simple("INFO", " ==== HMI ==== INFO: IsEnglishWord no eng\n");
                printlog(3, "INFO", "display/igdt/extend/ui_auto_add_line.cpp", "IsEnglishWord", 0x187,
                         " ==== HMI ==== INFO: IsEnglishWord no eng\n");
#endif
                english = false;
                break;
            }
        }
    }
#ifndef HMI_HOST_TEST
    log_simple("INFO", " ==== HMI ==== INFO: IsEnglishWord ret [%d]\n", english ? 1 : 0);
    printlog(3, "INFO", "display/igdt/extend/ui_auto_add_line.cpp", "IsEnglishWord", 0x18e,
             " ==== HMI ==== INFO: IsEnglishWord ret [%d]\n", english ? 1 : 0);
#endif
    return english;
}

// Lays out one line from text: line->fit wchars fit the width; the line
// takes line->len of them and *next is where the next line starts.
// STOCK-QUIRK: two paths set *next but leave line->len at 0: a non-English
// word with no non-ASCII character, and a non-English empty word. Neither
// can happen (an empty word counts as English).
// STOCK-QUIRK: the word buffer is not cleared between words, and holds the
// word's characters back to front; only the ASCII test reads it.
// 0x00286618 UiAutoAddLine::BreakLine
void UiAutoAddLine::BreakLine(const IgdtWchar* text, const IgdtWchar** next, Line* line, unsigned id) {
    if (*text == 0) return;
    line->start = text;
    IgdtTextFit fit;
    fit.text = text;
    fit.width = 0;
    fit.count = 0;
    fit.font = 0x30;   // above 47: the layout's own font
    fit.arg8 = 4;
    m_fit(id, &fit);
    const uint8_t fit_count = fit.count;
    line->fit = fit_count;
    line->width = fit.width;
    IgdtWchar word[100];
    memset(word, 0, sizeof(word));

    uint8_t n = 0;
    const IgdtWchar* p = text;
    if (fit_count != 0) {
        for (;;) {
            if (*p == m_sep) {
                line->len = n;
                *next = p + m_sep_count;
                return;
            }
            ++n;
            ++p;
            if (n == fit_count) break;
        }
    }
    if (!m_wrap || *p == 0) {
        line->len = fit_count;
        *next = p;
        return;
    }
    if (*p == m_break) {
        line->len = fit_count;
        *next = p + 1;
        return;
    }
    if (n == 0) {
        line->len = line->fit;
        *next = p;
        return;
    }
    // Walk back from the cut to a space.
    const IgdtWchar* q = p;
    const IgdtWchar* before = p - 2;
    uint8_t k = 0;   // word length collected
    for (;;) {
        const IgdtWchar* space = q - 1;
        if (q[-1] == m_break) {
            if (!IsEnglishWord(word, k)) {
                // End after the word's last non-ASCII character.
                while (k != 0) {
                    if (!IsPrintableAscii(space[k])) {
                        line->len = (uint8_t)(k + n);
                        *next = space + k + 1;
                        return;
                    }
                    --k;
                }
                *next = p;
                return;
            }
            if (line->start <= before) {
                if (q[-2] != m_break) {
                    line->len = n;
                    *next = q;
                    return;
                }
                // A run of spaces: go on only if it reaches the line start.
                for (const IgdtWchar* r = before; r != line->start;) {
                    --r;
                    if (*r != q[-2]) {
                        line->len = n;
                        *next = q;
                        return;
                    }
                }
            }
        } else if (k < 100) {
            word[k++] = q[-1];
        }
        --n;
        --before;
        if (n == 0) {
            line->len = line->fit;
            *next = p;
            return;
        }
        q = space;
    }
}

// STOCK-QUIRK: at most 200 lines; the rest of the text is dropped. Line
// starts are 16-bit offsets. When the fit returns 0 wchars, BreakLine
// makes no progress (unless the text starts with the break character):
// every line starts at the same place and Split stops after 200 empty
// lines.
// 0x00286874 UiAutoAddLine::Split
void UiAutoAddLine::Split(const IgdtWchar* text, unsigned id) {
    Reset();
    if (*text == 0) return;
    ++m_count;
    const IgdtWchar* next = text;
    BreakLine(text, &next, &m_lines[0], id);
    for (int i = 1; i < kMaxLines; ++i) {
        m_starts[i] = (uint16_t)(next - text);
        if (*next == 0) return;
        ++m_count;
        BreakLine(next, &next, &m_lines[i], id);
    }
}

// Stock copies the line from line 0's start plus the line's offset.
// DEVIATION: stock copies len wchars into a 100-wchar buffer unchecked (a
// line longer than 99, or 96 with "...", overruns it); ours cuts the line
// to fit.
// 0x0028692c UiAutoAddLine::SetLineText
void UiAutoAddLine::SetLineText(unsigned id, int i, bool ellipsis) const {
    IgdtWchar buf[kLineBuf];
    memset(buf, 0, sizeof(buf));
    unsigned len = m_lines[i].len;
    const bool dots = ellipsis && i == m_count - 1;
    const unsigned max = dots ? kLineBuf - 4 : kLineBuf - 1;
    if (len > max) len = max;
    if (m_lines[0].start) memcpy(buf, m_lines[0].start + m_starts[i], len * sizeof(IgdtWchar));
    if (dots) {
        buf[len] = '.';
        buf[len + 1] = '.';
        buf[len + 2] = '.';
        buf[len + 3] = 0;
    } else {
        buf[len] = 0;
    }
    for (int j = 0; j < kLineBuf; ++j) {
        if (buf[j] == '\n') buf[j] = ' ';
    }
    m_set_text(id, buf);
}

// No origin tag: the branches of VMultiTextCtrl::SetText (0x002e3140).
MultiTextPlan MultiTextDistribute(int32_t lines, int32_t texts) {
    MultiTextPlan p;
    p.line_texts = 0;
    p.rest_text = -1;
    if (texts <= 0 || lines <= 0) return p;
    if (lines == 1) {
        p.rest_text = 0;
    } else if (texts < lines) {
        p.line_texts = texts - 1;
        p.rest_text = texts - 1;
    } else {
        p.line_texts = lines;
    }
    return p;
}
