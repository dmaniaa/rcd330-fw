// File name is ours; stock name unknown.
// Host tests for display/igdt/igdt_text.cpp over the stock fonts and the
// generated text layouts: IGDT_MeasureText (0x00322304), the glyph metrics
// of 0x003224b0, the text fit (0x00322238) and IGDT_SetGroupWidth
// (0x003231c8). Built only with the real assets (RCD330_GEN_DIR and
// HMI_GRESFILES, see tools/build_hmi.sh --host-tests).
#include <stdlib.h>

#include <string>
#include <vector>

#include "display/igdt/igdt_gl.h"
#include "display/igdt/igdt_runtime.h"
#include "display/igdt/igdt_text.h"
#include "service/osal/osal_api.h"
#include "tests/test_runner.h"

// The drawing half of igdt_text.cpp is not exercised here; these satisfy the
// linker in place of igdt_gl.cpp and libOSAL.
IgdtDrawState& IgdtCurrentState() {
    static IgdtDrawState state;
    return state;
}
void IgdtDrawTextCoverage(const IgdtTextCoverage&) {}
extern "C" void log_simple(const char*, const char*, ...) {}

namespace {

std::vector<IgdtWchar> W(const char* s) {
    std::vector<IgdtWchar> w;
    while (*s) w.push_back((unsigned char)*s++);
    w.push_back(0);
    return w;
}

std::vector<IgdtWchar> Repeat(IgdtWchar c, unsigned n) {
    std::vector<IgdtWchar> w(n, c);
    w.push_back(0);
    return w;
}

bool TextIs(const IgdtWchar* text, const char* want) {
    for (; *want; ++want, ++text) {
        if (*text != (unsigned char)*want) return false;
    }
    return *text == 0;
}

// The opt directory holding gresfiles/ (fonts are "gresfiles/<name>.ttf").
std::string FontRoot() {
    const char* gres = getenv("HMI_GRESFILES");
    if (!gres || !*gres) return std::string();
    std::string root(gres);
    const size_t slash = root.find_last_of('/');
    return slash == std::string::npos ? std::string(".") : root.substr(0, slash);
}

// A FreeType Latin style (0..23) text id whose layout allows "..." (align
// bits 6-7 bit 1) and is wide enough for a few words.
unsigned FindEllipsisLayout() {
    for (unsigned id = 0; id < g_igdtTablesVw.text_layout_count && id < 0xe3f; ++id) {
        const IgdtTextLayout& l = g_igdtTablesVw.text_layouts[id];
        if (l.font < 0x18 && l.width >= 200 && l.width <= 400 && ((l.align >> 6) & 2)) return id;
    }
    return 0xffff;
}

IgdtTextFit Measure(unsigned id, const std::vector<IgdtWchar>& text, int16_t delta = 0, uint8_t font = 0x30) {
    IgdtTextFit m;
    m.text = &text[0];
    m.width = 0;
    m.count = 0;
    m.font = font;
    m.arg8 = 0;
    CHECK_EQ(IgdtMeasureText(g_igdtTablesVw, id, delta, &m), IGDT_OK);
    return m;
}

void test_measure_text_metrics() {
    const std::string root = FontRoot();
    CHECK(!root.empty());
    CHECK(IgdtTextInit(root.c_str()));

    const unsigned id = FindEllipsisLayout();
    CHECK(id != 0xffff);
    if (id == 0xffff) return;
    const IgdtTextLayout& layout = g_igdtTablesVw.text_layouts[id];

    // ASCII: fits, so the output is the text itself in the measure buffer
    // (stock 0x00e512ac), bit 7 clear, the style byte otherwise unchanged.
    const std::vector<IgdtWchar> hello = W("Hello");
    IgdtTextFit m = Measure(id, hello);
    CHECK(m.text != &hello[0]);
    CHECK(TextIs(m.text, "Hello"));
    CHECK_EQ(m.count, 5);
    CHECK_EQ(m.font, 0x30);
    CHECK(m.width > 0 && m.width < layout.width);
    // The measured width is the text fit's width (same line layout).
    IgdtTextFit fit;
    fit.text = &hello[0];
    fit.width = fit.count = 0;
    fit.font = 0x30;
    fit.arg8 = 0;
    CHECK_EQ(IgdtFitText(g_igdtTablesVw, id, 0, &fit), IGDT_OK);
    CHECK_EQ(fit.width, m.width);
    const std::vector<IgdtWchar> hello2 = W("HelloHello");
    CHECK(Measure(id, hello2).width > m.width);
    // An explicit style (bits 0-6 <= 47) replaces the layout's font.
    const uint8_t other = (uint8_t)(layout.font == 2 ? 3 : 2);
    CHECK_EQ(Measure(id, hello, 0, other).font, other);

    // CJK: the Latin style has no U+4E2D / U+6587, so both come from the
    // fallback face (style + 24, FZHT_GB18030).
    std::vector<IgdtWchar> cjk;
    cjk.push_back(0x4e2d);
    cjk.push_back(0x6587);
    cjk.push_back(0);
    m = Measure(id, cjk);
    CHECK_EQ(m.count, 2);
    CHECK(m.width > 0);
    CHECK((m.font & 0x80) == 0);
    IgdtGlyphInfo g;
    CHECK_EQ(IgdtGlyphMetrics(0x4e2d, layout.font, &g), IGDT_OK);
    CHECK(g.advance > 0 && g.w > 0);
    CHECK_EQ(g.line_h, IgdtStyleLineHeight(layout.font));
    CHECK_EQ(IgdtGlyphMetrics('H', layout.font, &g), IGDT_OK);
    CHECK(g.advance > 0 && g.top >= 0);
    // A style >= 48 or a NULL output: 0x10ff.
    CHECK_EQ(IgdtGlyphMetrics('H', 0x30, &g), IGDT_ERR_RANGE);
    CHECK_EQ(IgdtGlyphMetrics('H', layout.font, 0), IGDT_ERR_RANGE);

    // Truncation: wider than the layout -> bit 7 set and "..." appended
    // (the measure turns the ellipsis on; the fit does not).
    const std::vector<IgdtWchar> wide = Repeat('W', 120);
    m = Measure(id, wide);
    CHECK((m.font & 0x80) != 0);
    CHECK(m.width <= layout.width);
    CHECK(m.count > 3);
    CHECK(m.text[m.count - 1] == '.' && m.text[m.count - 2] == '.' && m.text[m.count - 3] == '.');
    CHECK(m.text[m.count] == 0);
    fit.text = &wide[0];
    fit.font = 0x30;
    CHECK_EQ(IgdtFitText(g_igdtTablesVw, id, 0, &fit), IGDT_OK);
    CHECK((fit.font & 0x80) != 0);
    CHECK(fit.count > m.count - 3);
    // The per-id width delta (0x00c55af0, read by 0x003220dc) narrows the box.
    const IgdtTextFit narrow = Measure(id, wide, -100);
    CHECK(narrow.width <= layout.width - 100);
    CHECK(narrow.count < m.count);

    // Out of range ids / NULL block: 0x1002.
    CHECK_EQ(IgdtMeasureText(g_igdtTablesVw, 0xe3f, 0, &m), IGDT_ERR_PARAM);
    CHECK_EQ(IgdtMeasureText(g_igdtTablesVw, id, 0, 0), IGDT_ERR_PARAM);

    // IGDT_SetGroupWidth: clip / touch width of a dynamic group (0x0052
    // progress bar foreground uses it), dirty only on a change.
    IgdtRuntime rt;
    IgdtRuntimeInit(rt, g_igdtTablesVw);
    const uint32_t grp = 0x40100166u;   // VBtnInfo
    IgdtClipRect before = {0, 0, 0, 0};
    CHECK_EQ(IgdtGetTouchArea(rt, grp, &before), IGDT_OK);
    CHECK_EQ(IgdtSetGroupWidth(rt, grp, 321), IGDT_OK);
    IgdtClipRect after = {0, 0, 0, 0};
    CHECK_EQ(IgdtGetTouchArea(rt, grp, &after), IGDT_OK);
    CHECK_EQ(after.w, 321);
    CHECK_EQ(after.x, before.x);
    CHECK_EQ(after.h, before.h);
    CHECK(IgdtConsumeDirty(rt));
    CHECK_EQ(IgdtSetGroupWidth(rt, grp, 321), IGDT_OK);
    CHECK(!IgdtConsumeDirty(rt));
    // Not a dynamic tag: 0x1004; a dynamic non-group or index >= 0x30ba: 0x1006.
    CHECK_EQ(IgdtSetGroupWidth(rt, 0x00100166u, 5), IGDT_ERR_BAD_TAG);
    CHECK_EQ(IgdtSetGroupWidth(rt, 0x42100284u, 5), IGDT_ERR_BAD_KIND);
    CHECK_EQ(IgdtSetGroupWidth(rt, 0x400fffffu, 5), IGDT_ERR_BAD_KIND);
    CHECK(!IgdtConsumeDirty(rt));

    IgdtTextTerm();
}

} // namespace

int main() {
    RUN_TEST(test_measure_text_metrics);
    return test_summary();
}
