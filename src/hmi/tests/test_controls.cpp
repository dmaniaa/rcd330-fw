// File name is ours; stock name unknown.
//
// Portable halves of the control library (display/base/control_layout):
// scene-node lookup (ControlCreator::GetElementRoot 0x002d6884), element
// rects (0x002d690c), CompositeItem layout (0x002c98f8 / 0x002c9168 /
// 0x002c9340) applied to the IGDT runtime, and the IgdtButtonBase touch
// state machine (0x002ea27c + ButtonBase::OnPress/OnRelease/OnLeave),
// the list / scrollbar / presets-bar maths (display/controls/list_math) and
// the SliderEngine state machine (SliderEngineCore).
#include <algorithm>
#include "control_logic/subsystem/display/pop_page_table.h"
#include <vector>

#include "display/base/control_layout.h"
#include "display/controls/controlbase/sliderengine_core.h"
#include "display/controls/list_math.h"
#include "display/igdt/extend/text_glow.h"
#include "display/igdt/extend/ui_auto_add_line.h"
#include "display/igdt/igdt_runtime.h"
#include "display/igdt/igdt_touch.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "tests/test_runner.h"

#ifdef HMI_HAVE_IGDT_TABLES
// 2.3 MB: never on the stack.
static IgdtRuntime g_rt;

static void test_screen_off_countdown() {
    int seconds = 10;
    for (int i = 0; i < 9; ++i) CHECK(!ScreenOffTick(seconds));
    CHECK(ScreenOffTick(seconds));
    CHECK(!ScreenOffTick(seconds));
    CHECK_EQ(seconds, 0);
}

static void test_screen_setup_controls() {
    const uint32_t tags[] = {0x401027fd, 0x40102807, 0x4010280d, 0x4010281d, 0x40102821,
                             0x40102826, 0x4010282b, 0x40102830};
    for (unsigned i = 0; i < sizeof(tags) / sizeof(tags[0]); ++i) {
        const IgdtNode* root = IgdtFindNodeByTag(g_igdtTablesVw, 0xef, tags[i]);
        IgdtButtonNodes nodes;
        uint32_t status[4];
        CHECK(IgdtParseSelectButtonNodes(g_igdtTablesVw, root, &nodes, status));
    }
}

static void test_control_creator_finds_appnoconn_and_info_nodes() {
    // vAppNoConnection (screen 0x04) control bars and VBtnInfo.
    const IgdtNode* bar1 = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x40100164u);
    const IgdtNode* bar2 = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x40100165u);
    const IgdtNode* btn_info = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x40100166u);
    CHECK(bar1 != 0);
    CHECK(bar2 != 0);
    CHECK(btn_info != 0);

    // vAppConnectInfo (screen 0x03) divider and Back button.
    const IgdtNode* divider = IgdtFindNodeByTag(g_igdtTablesVw, 0x03, 0x40100163u);
    const IgdtNode* btn_back = IgdtFindNodeByTag(g_igdtTablesVw, 0x03, 0x4010015du);
    CHECK(divider != 0);
    CHECK(btn_back != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0xdeadbeefu) == 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0xff, 0x40100166u) == 0);
    // A node of another screen is not found through screen 0x04.
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x4010015du) == 0);
}

static void test_element_rects() {
    int x = -1, y = -1, w = -1, h = -1;
    // bar1: nine images stacked at (0, 386); union of their texture sizes.
    const IgdtNode* bar1 = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x40100164u);
    CHECK(IgdtCalcNodeRect(g_igdtTablesVw, bar1, &x, &y, &w, &h));
    CHECK_EQ(x, 0);
    CHECK_EQ(y, 386);
    CHECK_EQ(w, 20);
    CHECK_EQ(h, 74);
    // A text node: stock gives it bottom = top - 1 (zero height).
    const IgdtNode* txt = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x4510005au);
    CHECK(txt != 0);
    CHECK(IgdtCalcNodeRect(g_igdtTablesVw, txt, &x, &y, &w, &h));
    CHECK_EQ(y, 402);
    CHECK_EQ(h, 0);
    CHECK(!IgdtCalcNodeRect(g_igdtTablesVw, 0, &x, &y, &w, &h));
}

static void test_9part_composite_size_updates_runtime() {
    IgdtRuntimeInit(g_rt, g_igdtTablesVw);
    const IgdtNode* bar1 = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x40100164u);
    CHECK(bar1 != 0);
    // vAppNoConnection 0x0033a660: CreateComposite(4, 0x40100164, 0, 0x182, 800, 0x5e, ICF_9_PARTS).
    CHECK(IgdtApplyCompositeSize(g_igdtTablesVw, g_rt, bar1, 0, 0x182, 800, 0x5e, ICF_9_PARTS));
    // The composite's own group is not translated: the item's origin is
    // the (x, y) it was built with, so its displacement stays 0.
    int16_t gx = -1, gy = -1;
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x40100164u, &gx, &gy), IGDT_OK);
    CHECK_EQ(gx, 0);
    CHECK_EQ(gy, 0);

    // Upper centre: moved right of the 10 px corner, stretched to 780 px.
    int16_t px = -1, py = -1;
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x4210027cu, &px, &py), IGDT_OK);
    CHECK_EQ(px, 10);
    CHECK_EQ(py, 0x182);
    CHECK(g_rt.dyn_img[0x27c].matrix[0] == 39.0f);
    CHECK(g_rt.dyn_img[0x27c].matrix[4] == 1.0f);
    // Middle centre: below the upper row, 780 x 74.
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x4210027fu, &px, &py), IGDT_OK);
    CHECK_EQ(px, 10);
    CHECK_EQ(py, 0x182 + 10);
    CHECK(g_rt.dyn_img[0x27f].matrix[0] == 39.0f);
    CHECK(g_rt.dyn_img[0x27f].matrix[4] == 1.0f);
    // Lower right corner at (800 - 10, 0x182 + 0x5e - 10), unscaled.
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x42100283u, &px, &py), IGDT_OK);
    CHECK_EQ(px, 790);
    CHECK_EQ(py, 0x182 + 0x5e - 10);
    CHECK(g_rt.dyn_img[0x283].matrix[0] == 1.0f);
    // The upper left corner is only sized, never moved.
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x4210027bu, &px, &py), IGDT_OK);
    CHECK_EQ(px, 0);
    CHECK_EQ(py, 0x182);
}

static void test_lcr_composite_size_updates_runtime() {
    IgdtRuntimeInit(g_rt, g_igdtTablesVw);
    // vAppConnectInfo 0x00345a60: CreateComposite(3, 0x40100163, 0, 0x3d, 800, 0xc, ICF_LCR).
    // Parts: 8 x 12 at x 0, 14 x 12 at x 8, 8 x 12 at x 22.
    const IgdtNode* divider = IgdtFindNodeByTag(g_igdtTablesVw, 0x03, 0x40100163u);
    CHECK(divider != 0);
    CHECK(IgdtApplyCompositeSize(g_igdtTablesVw, g_rt, divider, 0, 0x3d, 800, 0xc, ICF_LCR));
    int16_t px = -1, py = -1;
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x42100269u, &px, &py), IGDT_OK);
    CHECK_EQ(px, 8);
    CHECK(g_rt.dyn_img[0x269].matrix[0] == 784.0f / 14.0f);
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x4210026au, &px, &py), IGDT_OK);
    CHECK_EQ(px, 792);
    CHECK_EQ(py, 0x3d);
    // A form whose part count does not match is refused (stock asserts).
    CHECK(!IgdtApplyCompositeSize(g_igdtTablesVw, g_rt, divider, 0, 0x3d, 800, 0xc, ICF_9_PARTS));
}

static void test_button_background_parts_move_their_groups() {
    IgdtRuntimeInit(g_rt, g_igdtTablesVw);
    // VBtnInfo's background (0x00100019): nine dynamic groups, each over a
    // state node; CreateImage gives each part its group as move id.
    const IgdtNode* btn = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x40100166u);
    CHECK(btn != 0);
    IgdtButtonNodes nodes;
    CHECK(IgdtParseButtonNodes(g_igdtTablesVw, btn, &nodes));
    CHECK_EQ(nodes.visibility_id, 0x01000044u);
    CHECK_EQ(nodes.touch_id, 0x40100167u);
    CHECK_EQ(nodes.dyn_id, 0x01000045u);
    CHECK(nodes.background != 0);
    CHECK_EQ(nodes.background->tag, 0x00100019u);
    CHECK(nodes.text_root != 0);
    CHECK_EQ(nodes.text_root->tag, 0x40100171u);
    // vAppNoConnection: CreateButton(4, 0x40100166, 0, 0x18c, 800, 0x54, ICF_9_PARTS).
    CHECK(IgdtApplyCompositeSize(g_igdtTablesVw, g_rt, nodes.background, 0, 0x18c, 800, 0x54, ICF_9_PARTS));
    int16_t gx = -1, gy = -1;
    // Upper right part group (images at x 30): moved by 790 - 30.
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x4010016au, &gx, &gy), IGDT_OK);
    CHECK_EQ(gx, 760);
    CHECK_EQ(gy, 0);
    // Lower left group (images at y 444): row starts at 0x18c + 0x54 - 20.
    CHECK_EQ(IgdtGetPosXY(g_rt, 0x4010016eu, &gx, &gy), IGDT_OK);
    CHECK_EQ(gx, 0);
    CHECK_EQ(gy, 0x18c + 0x54 - 20 - 444);
    // Middle centre images: scaled to (780 / 20, 44 / 20).
    CHECK(g_rt.dyn_img[0x294].matrix[0] == 39.0f);
    CHECK(g_rt.dyn_img[0x294].matrix[4] == 2.2f);
}

static void test_back_and_info_button_nodes() {
    IgdtRuntimeInit(g_rt, g_igdtTablesVw);
    // vAppConnectInfo Back (screen 0x03): visibility branch above a content
    // group whose background is a single LCR composite and that has no text.
    const IgdtNode* back = IgdtFindNodeByTag(g_igdtTablesVw, 0x03, 0x4010015du);
    CHECK(back != 0);
    IgdtButtonNodes nodes;
    CHECK(IgdtParseButtonNodes(g_igdtTablesVw, back, &nodes));
    CHECK_EQ(nodes.visibility_id, 0x01000041u);
    CHECK_EQ(nodes.touch_id, 0x4010015eu);
    CHECK_EQ(nodes.dyn_id, 0x01000042u);
    CHECK(nodes.background != 0);
    CHECK_EQ(nodes.background->tag, 0x4010015fu);
    CHECK(!nodes.background_is_branch);
    CHECK(nodes.text_root == 0);
    // vAppConnectInfo 0x00345a60: CreateButton(3, 0x4010015d, 0x2cf, 1, 0x3d, 0x3d, ICF_LCR).
    CHECK(IgdtApplyCompositeSize(g_igdtTablesVw, g_rt, nodes.background, 0x2cf, 1, 0x3d, 0x3d, ICF_LCR));

    // VBtnInfo (screen 0x04): plain background, one label (text id 28 =
    // 0x1c, the "Info" string vAppNoConnection sets).
    const IgdtNode* info = IgdtFindNodeByTag(g_igdtTablesVw, 0x04, 0x40100166u);
    CHECK(info != 0);
    CHECK(IgdtParseButtonNodes(g_igdtTablesVw, info, &nodes));
    CHECK(!nodes.background_is_branch);
    IgdtTextPart parts[4];
    CHECK_EQ(IgdtCollectButtonTexts(g_igdtTablesVw, nodes, parts, 4), 1);
    CHECK_EQ(parts[0].text_id, 28u);
}

static void test_select_button_nodes() {
    // Tuner main page band button (screen 0xf9, 0x0011dba0 / 0x0012411c):
    // touch, a 9-part background, a status branch and one label.
    const IgdtNode* band = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x40102ddau);
    CHECK(band != 0);
    IgdtButtonNodes nodes;
    uint32_t status[4];
    CHECK(IgdtParseSelectButtonNodes(g_igdtTablesVw, band, &nodes, status));
    CHECK_EQ(nodes.visibility_id, 0u);
    CHECK_EQ(nodes.touch_id, 0x40102ddbu);
    CHECK(nodes.background != 0);
    CHECK_EQ(nodes.background->tag, 0x00100019u);
    CHECK(!nodes.background_is_branch);
    CHECK_EQ(nodes.dyn_id, IgdtNodeDynId(IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x01001021u)));
    // Status child 0 has one part, child 1 two or more: [1] and [3] come from it,
    // [2] stays empty (there is no third status child).
    CHECK_EQ(status[0], 0x03001974u);
    CHECK_EQ(status[1], 0x03001975u);
    CHECK_EQ(status[2], 0u);
    CHECK_EQ(status[3], 0x03001974u);
    CHECK(nodes.text_root != 0);
    CHECK_EQ(nodes.text_root->tag, 0x45100d5bu);
}

static void test_dynamic_button_nodes() {
    // The first preset of the tuner presets bar (screen 0xf9, bar 0x40102d9c):
    // branch 0x01000ffe of two groups (normal / pressed), each starting with
    // the shared touch group 0x40102d9e. 0x002d94c8 builds a VDynamicButton
    // with dyn id eidx | branch, the node rect and one touch id per child.
    const IgdtNode* btn = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x01000ffeu);
    CHECK(btn != 0);
    CHECK_EQ(IgdtDynamicControlId(btn, false), 0x01000ffeu);
    uint32_t ids[4] = {0, 0, 0, 0};
    int missing = -1;
    CHECK_EQ(IgdtCollectDynamicButtonTouchIds(g_igdtTablesVw, btn, ids, 4, &missing), 2);
    CHECK_EQ(missing, 0);
    CHECK_EQ(ids[0], 0x40102d9eu);
    CHECK_EQ(ids[1], 0x40102d9eu);
    int x = 0, y = 0, w = 0, h = 0;
    CHECK(IgdtCalcNodeRect(g_igdtTablesVw, btn, &x, &y, &w, &h));
    CHECK_EQ(x, 26);
    CHECK_EQ(y, 192);
    CHECK_EQ(w, 148);
    CHECK_EQ(h, 186);
    // max caps the output, not the count of children walked.
    CHECK_EQ(IgdtCollectDynamicButtonTouchIds(g_igdtTablesVw, btn, ids, 1, &missing), 1);
    // A group is no dynamic button.
    CHECK_EQ(IgdtDynamicControlId(IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x40102d9cu), false), 0u);
}

static void test_dynamic_item_ids() {
    // VTunerMainPage (0x0012411c) builds VDynamicItems through 0x002d79b0
    // from branch 0x01001020 and state 0x430002da: dyn id eidx | kind. Only
    // the item creator (0x002d71b0) takes a state.
    const IgdtNode* branch = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x01001020u);
    const IgdtNode* state = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x430002dau);
    CHECK(branch != 0);
    CHECK(state != 0);
    CHECK_EQ(IgdtDynamicControlId(branch, true), 0x01001020u);
    CHECK_EQ(IgdtDynamicControlId(state, true), 0x03001991u);
    CHECK_EQ(IgdtDynamicControlId(state, false), 0u);
    CHECK_EQ(IgdtDynamicControlId(0, true), 0u);
}

static void test_switcher_nodes() {
    // The presets bar's bank switcher (0x40102dbe, screen 0xf9): child 1 is
    // the LCR indicator CreateSwitcher (0x002d82b4) builds; the track is the
    // root's rect.
    const IgdtNode* root = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x40102dbeu);
    CHECK(root != 0);
    CHECK_EQ((int)root->child_count, 2);
    const IgdtNode* ind = IgdtNodeChild(g_igdtTablesVw, root, 1);
    CHECK(ind != 0);
    CHECK_EQ(ind->tag, 0x40102dbfu);
    CHECK(IgdtNodeChild(g_igdtTablesVw, root, 2) == 0);
    int x, y, w, h;
    CHECK(IgdtCalcNodeRect(g_igdtTablesVw, root, &x, &y, &w, &h));
    CHECK_EQ(w, 487);
    int ix, iy, iw, ih;
    CHECK(IgdtCalcNodeRect(g_igdtTablesVw, ind, &ix, &iy, &iw, &ih));
    CHECK_EQ(iw, 171);
    // Three banks: the last position ends at the track's end.
    const double step = SwitcherIndicatorStep(w, 3, iw);
    CHECK_EQ(SwitcherIndicatorX(0, 3, w, step), 0);
    CHECK_EQ(SwitcherIndicatorX(2, 3, w, step) + iw, w);
}

static void test_elastic_page_nodes() {
    // The presets bar root (0x40102d9c) holds three bank groups 800 px
    // apart; CreateTunerPresetsBar asks CreateElastic (0x002dbb14) for at
    // most three pages.
    const IgdtNode* bar = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x40102d9cu);
    CHECK(bar != 0);
    CHECK_EQ(ElasticPageCount(bar, 3), 3);
    CHECK_EQ(ElasticPageCount(bar, 2), 2);
    CHECK_EQ(ElasticPageCount(bar, 0), 0);
    CHECK_EQ(ElasticPageCount(0, 3), 0);
    const uint32_t pages[] = {0x40102d9du, 0x40102da8u, 0x40102db3u};
    int x0 = 0;
    for (int i = 0; i < 3; ++i) {
        const IgdtNode* page = IgdtNodeChild(g_igdtTablesVw, bar, i);
        CHECK(page != 0);
        CHECK_EQ(page->tag, pages[i]);
        int x, y, w, h;
        CHECK(IgdtCalcNodeRect(g_igdtTablesVw, page, &x, &y, &w, &h));
        if (i == 0) x0 = x;
        CHECK_EQ(x - x0, i * 800);
    }
}

static void test_composite_text_nodes() {
    // The first preset button's name group (0x00100993 under 0x01000ffe,
    // screen 0xf9) holds three texts; the second's (0x00100995) holds the
    // same text twice. CreateCompositeText (0x002def60) keeps one id per
    // text, duplicates included.
    IgdtTextPart parts[8];
    int ids[8];
    const IgdtNode* three = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x00100993u);
    CHECK(three != 0);
    CHECK_EQ(IgdtCollectCompositeTexts(g_igdtTablesVw, three, parts, ids, 8), 3);
    CHECK_EQ(ids[0], 3288);
    CHECK_EQ(ids[1], 3289);
    CHECK_EQ(ids[2], 3290);
    CHECK_EQ(parts[0].text_id, 3288u);
    CHECK_EQ(parts[0].move_id, 0u);
    const IgdtNode* two = IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x00100995u);
    CHECK(two != 0);
    CHECK_EQ(IgdtCollectCompositeTexts(g_igdtTablesVw, two, parts, ids, 8), 2);
    CHECK_EQ(ids[0], 3292);
    CHECK_EQ(ids[1], 3292);
    CHECK_EQ(IgdtCollectCompositeTexts(g_igdtTablesVw, two, parts, ids, 1), 1);
    CHECK_EQ(IgdtCollectCompositeTexts(g_igdtTablesVw, 0, parts, ids, 8), 0);
}

static void test_presets_bar_tags() {
    // CreateTunerPresetsBar (0x002d9c94) over the bar 0x40102d9c: three
    // pages of ten branches; six passes of 3 x 5 branches each.
    PresetsBarTags tags;
    IgdtCollectPresetsBarTags(g_igdtTablesVw, IgdtFindNodeByTag(g_igdtTablesVw, 0xf9, 0x40102d9cu), &tags);
    CHECK_EQ((int)tags.buttons.size(), 90);
    CHECK_EQ(tags.buttons[0], 0x01000ffeu);    // page 0, branch 0
    CHECK_EQ(tags.buttons[1], 0x01000fffu);
    CHECK_EQ(tags.buttons[15], 0x01001003u);   // pass 1: page 0, branch 5
    CHECK_EQ(tags.buttons[30], 0x01000ffeu);   // pass 2 repeats pass 0's branches
    CHECK_EQ((int)tags.texts.size(), (int)tags.nums.size());
    CHECK_EQ((int)tags.texts.size(), 90);
    CHECK_EQ(tags.texts[0], 0x00100993u);      // branch 0, state 0: name group
    CHECK_EQ(tags.nums[0], 0x45100cc7u);       // and its number text
    // Pass 2 takes state child 1 (0x00100994) of the same branch.
    CHECK_EQ(tags.texts[30], 0x00100995u);
    CHECK_EQ(tags.nums[30], 0x45100cc9u);
    // Pass 4 asks for state child 2. Every branch of this bar has only two
    // states, so it falls back to state 0, as stock does.
    CHECK_EQ(tags.texts[60], 0x00100993u);
    CHECK_EQ(tags.nums[60], 0x45100cc7u);
    for (int p = 0; p < 6; ++p) CHECK_EQ(tags.missing[p], 0);
    PresetsBarTags none;
    IgdtCollectPresetsBarTags(g_igdtTablesVw, 0, &none);
    CHECK(none.buttons.empty());
}

static void test_station_list_row_nodes() {
    // VTunerStationListPage (0x0016f310) builds each VStationListBtnCtrl
    // from screen 0xfb: two backgrounds through 0x002d8800 (first row:
    // tag 0x40102e21 with form 3 and tag 0x40102e1f with form 0), the separator
    // composite (tag 0x40102e33), and the row's icon / text nodes.
    const uint32_t tags[] = {0x40102e21u, 0x40102e1fu, 0x40102e33u, 0x40102e1du, 0x40102e1eu, 0x40102e2du,
                             0x40102e30u};
    for (size_t i = 0; i < sizeof(tags) / sizeof(tags[0]); ++i) {
        CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0xfb, tags[i]) != 0);
    }
    // The last of the 18 pool rows (3 pages of 6).
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0xfb, 0x40102fa4u) != 0);
}

static void test_status_line_comes_from_the_page_screens() {
    // Screen layers (scr_table+0): tuner 0, AppNoConn 1, AppConnectInfo 2.
    CHECK_EQ(IgdtScreenLayer(g_igdtTablesVw, 0xf9), 0);
    CHECK_EQ(IgdtScreenLayer(g_igdtTablesVw, 0x04), 1);
    CHECK_EQ(IgdtScreenLayer(g_igdtTablesVw, 0x03), 2);
    CHECK_EQ(IgdtScreenLayer(g_igdtTablesVw, 0xfe), 5);
    // 0x03 starts with an opaque full-screen background (0x02100000), which
    // hides the status line that 0x04 draws on the layer below.
    int x = -1, y = -1, w = -1, h = -1;
    const IgdtNode* bg = IgdtFindNodeByTag(g_igdtTablesVw, 0x03, 0x02100000u);
    CHECK(bg != 0);
    CHECK(IgdtCalcNodeRect(g_igdtTablesVw, bg, &x, &y, &w, &h));
    CHECK_EQ(x, 0);
    CHECK_EQ(y, 0);
    CHECK_EQ(w, 800);
    CHECK_EQ(h, 480);
}

// VPopupLoading (0x00337110) on screen 0xed: its background composite
// (node 0x40102777) has image parts, and its text's move group (node
// 0x40102778) exists.
static void test_popup_loading() {
    const IgdtNode* bg = IgdtFindNodeByTag(g_igdtTablesVw, 0xed, 0x40102777u);
    CHECK(bg != 0);
    IgdtImagePart parts[16];
    CHECK(IgdtCollectCompositeParts(g_igdtTablesVw, bg, parts, 16) > 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0xed, 0x40102778u) != 0);
}
// Climate screen IGDT scene tags check (screens 0x08, 0x1e..0x24, 0xa5).
static void test_climate_screen_nodes() {
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x08, 0x4010036bu) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x1e, 0x40100b6du) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x1f, 0x40100b7au) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x20, 0x40100c0cu) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x21, 0x40100c50u) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x22, 0x40100c93u) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x23, 0x40100ce3u) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0x24, 0x40100cfau) != 0);
    CHECK(IgdtFindNodeByTag(g_igdtTablesVw, 0xa5, 0x40102388u) != 0);

    // Climate Main (0x1f) footer buttons have dynamic branch/state status nodes
    // that AttachButtonIcon (0x002dc1c4 / 0x002de43c) wraps in a VMoveableItem
    // so SetCenterAligned(true) + SetSize centers them inside resized buttons.
    const uint32_t selBtns[] = {0x40100b9du, 0x40100ba3u, 0x40100ba9u, 0x40100bbbu, 0x40100b8bu};
    for (unsigned i = 0; i < sizeof(selBtns) / sizeof(selBtns[0]); ++i) {
        const IgdtNode* root = IgdtFindNodeByTag(g_igdtTablesVw, 0x1f, selBtns[i]);
        CHECK(root != 0);
        IgdtButtonNodes bn;
        uint32_t st[4] = {0, 0, 0, 0};
        CHECK(IgdtParseSelectButtonNodes(g_igdtTablesVw, root, &bn, st));
        CHECK(bn.status_node != 0);
        CHECK((bn.status_node->tag & IGDT_TAG_DYNAMIC) != 0);
        const uint32_t kind = (bn.status_node->tag & IGDT_TAG_KIND_MASK) >> 24;
        CHECK(kind == IGDT_KIND_STATE || (kind == IGDT_KIND_BRANCH && bn.status_node->child_count != 0));
        int x = 0, y = 0, w = 0, h = 0;
        CHECK(IgdtCalcNodeRect(g_igdtTablesVw, bn.status_node, &x, &y, &w, &h));
        CHECK(w > 0 && h > 0);
    }
    const IgdtNode* heaterRoot = IgdtFindNodeByTag(g_igdtTablesVw, 0x1f, 0x40100bb5u);
    CHECK(heaterRoot != 0);
    IgdtButtonNodes hbn;
    CHECK(IgdtParseButtonNodes(g_igdtTablesVw, heaterRoot, &hbn));
    CHECK(hbn.status_node != 0);
    CHECK((hbn.status_node->tag & IGDT_TAG_DYNAMIC) != 0);
    const uint32_t hkind = (hbn.status_node->tag & IGDT_TAG_KIND_MASK) >> 24;
    CHECK(hkind == IGDT_KIND_STATE || (hkind == IGDT_KIND_BRANCH && hbn.status_node->child_count != 0));
}

// System/thermal/battery/OPS/climate/speller popup IGDT scene tags check.
static void test_system_popup_nodes() {
    struct CompCheck { uint8_t scr; uint32_t tag; int expected_parts; };
    const CompCheck comps[] = {
        {0x7e, 0x401021cbu, 9},
        {0x93, 0x40102288u, 9},
        {0x94, 0x40102289u, 9}, {0x94, 0x4010228au, 1},
        {0x95, 0x40102291u, 9}, {0x95, 0x40102292u, 1},
        {0x96, 0x40102299u, 9}, {0x96, 0x4010229au, 1},
        {0x97, 0x401022a1u, 9},
        {0x98, 0x401022a2u, 9},
        {0xbe, 0x40102506u, 9}, {0xbe, 0x40102507u, 1},
    };
    for (unsigned i = 0; i < sizeof(comps) / sizeof(comps[0]); ++i) {
        const IgdtNode* root = IgdtFindNodeByTag(g_igdtTablesVw, comps[i].scr, comps[i].tag);
        CHECK(root != 0);
        IgdtImagePart parts[16];
        CHECK_EQ(IgdtCollectCompositeParts(g_igdtTablesVw, root, parts, 16), comps[i].expected_parts);
    }
    struct BtnCheck { uint8_t scr; uint32_t tag; };
    const BtnCheck btns[] = {
        {0x94, 0x4010228bu}, {0x95, 0x40102293u}, {0x96, 0x4010229bu}, {0xbe, 0x40102508u},
    };
    for (unsigned i = 0; i < sizeof(btns) / sizeof(btns[0]); ++i) {
        const IgdtNode* root = IgdtFindNodeByTag(g_igdtTablesVw, btns[i].scr, btns[i].tag);
        CHECK(root != 0);
        IgdtButtonNodes bn;
        CHECK(IgdtParseButtonNodes(g_igdtTablesVw, root, &bn));
        IgdtTextPart tparts[8];
        CHECK(IgdtCollectButtonTexts(g_igdtTablesVw, bn, tparts, 8) >= 1);
    }
}
#endif

static void test_button_touch_state_machine() {
    // Normal press -> Pressed, no click yet.
    ButtonClickResult r = EvalButtonTouch(BTN_NORMAL, IGDT_TOUCH_PRESS);
    CHECK(r.state_changed);
    CHECK_EQ(r.new_state, (int)BTN_PRESSED);
    CHECK(!r.clicked);

    // Release inside -> Normal + clicked.
    r = EvalButtonTouch(BTN_PRESSED, IGDT_TOUCH_RELEASE);
    CHECK(r.state_changed);
    CHECK_EQ(r.new_state, (int)BTN_NORMAL);
    CHECK(r.clicked);

    // Release with drag-out cancel (0x80000003) -> Normal, NOT clicked.
    r = EvalButtonTouch(BTN_PRESSED, IGDT_TOUCH_RELEASE | IGDT_TOUCH_CANCEL_OUTSIDE);
    CHECK(r.state_changed);
    CHECK_EQ(r.new_state, (int)BTN_NORMAL);
    CHECK(!r.clicked);

    // Release with page-change cancel (0x40000003) -> Normal, NOT clicked.
    r = EvalButtonTouch(BTN_PRESSED, IGDT_TOUCH_RELEASE | IGDT_TOUCH_CANCEL_PAGE);
    CHECK(r.state_changed);
    CHECK_EQ(r.new_state, (int)BTN_NORMAL);
    CHECK(!r.clicked);

    // Dragging out while still down (0x80000000, a move) -> Normal (OnLeave).
    r = EvalButtonTouch(BTN_PRESSED, IGDT_TOUCH_MOVE | IGDT_TOUCH_CANCEL_OUTSIDE);
    CHECK(r.state_changed);
    CHECK_EQ(r.new_state, (int)BTN_NORMAL);
    CHECK(!r.clicked);

    // A plain move changes nothing.
    r = EvalButtonTouch(BTN_PRESSED, IGDT_TOUCH_MOVE);
    CHECK(!r.state_changed);
    CHECK_EQ(r.new_state, (int)BTN_PRESSED);
    CHECK(!r.clicked);

    // A disabled button neither changes state nor clicks.
    r = EvalButtonTouch(BTN_DISABLED, IGDT_TOUCH_PRESS);
    CHECK(!r.state_changed);
    CHECK_EQ(r.new_state, (int)BTN_DISABLED);
    r = EvalButtonTouch(BTN_DISABLED, IGDT_TOUCH_RELEASE);
    CHECK(!r.state_changed);
    CHECK(!r.clicked);
}

static void test_composite_parts_lcr_and_uml() {
    // Three 10 x 10 parts all at the composite origin.
    CompositePart p[3];
    for (int i = 0; i < 3; ++i) {
        p[i].rel_x = 0;
        p[i].rel_y = 0;
        p[i].w = 10;
        p[i].h = 10;
        p[i].x_set = false;
        p[i].y_set = false;
    }
    CHECK(ComposeCompositeParts(ICF_LCR, 100, 30, p, 3));
    CHECK(!p[0].x_set);
    CHECK_EQ(p[0].h, 30);
    CHECK(p[1].x_set);
    CHECK_EQ(p[1].rel_x, 10);
    CHECK_EQ(p[1].w, 80);
    CHECK_EQ(p[2].rel_x, 90);
    CHECK_EQ(p[2].w, 10);

    for (int i = 0; i < 3; ++i) {
        p[i].rel_x = 0;
        p[i].rel_y = 0;
        p[i].w = 10;
        p[i].h = 10;
        p[i].x_set = false;
        p[i].y_set = false;
    }
    CHECK(ComposeCompositeParts(ICF_UML, 30, 100, p, 3));
    CHECK_EQ(p[0].w, 30);
    CHECK(p[1].y_set);
    CHECK_EQ(p[1].rel_y, 10);
    CHECK_EQ(p[1].h, 80);
    CHECK_EQ(p[2].rel_y, 90);
    CHECK(!ComposeCompositeParts(ICF_ONE_PART, 30, 100, p, 3));
    CHECK(!ComposeCompositeParts(7, 30, 100, p, 3));
}

static void test_switcher_indicator_math() {
    CHECK_EQ(ClampToCount(5, 3), 2);
    CHECK_EQ(ClampToCount(-1, 3), 0);
    CHECK_EQ(ClampToCount(1, 3), 1);
    CHECK_EQ(ClampToCount(0, 0), 0);
    // Three pages on a 300 px track with a 60 px indicator: 100 px per page,
    // 20 px extra per index so the last position ends at the track's end.
    const double step = SwitcherIndicatorStep(300, 3, 60);
    CHECK(step == 20.0);
    CHECK_EQ(SwitcherIndicatorX(0, 3, 300, step), 0);
    CHECK_EQ(SwitcherIndicatorX(2, 3, 300, step), 240);
    // One page: centred.
    const double one = SwitcherIndicatorStep(300, 1, 60);
    CHECK(one == 120.0);
    CHECK_EQ(SwitcherIndicatorX(0, 1, 300, one), 120);
    CHECK_EQ(SwitcherIndicatorX(0, 0, 300, step), 0);
}

static void test_elastic_shift_math() {
    // The presets bar's elastic (CreateTunerPresetsBar): x 0, width 800,
    // margin 0xae on screen 0xf9, three 800 px pages at 0 / 800 / 1600.
    const int m = 0xae;
    CHECK_EQ(ElasticClampShift(300, 0, 1600, 800, 0, 800, m), m);           // first page held at the margin
    CHECK_EQ(ElasticClampShift(-2000, 0, 1600, 800, 0, 800, m), 800 - m - 2400);   // last page held
    CHECK_EQ(ElasticClampShift(-100, 0, 1600, 800, 0, 800, m), -100);
    // Steps grow with the tick count (factor 200 is the ctor default) and
    // never overshoot the remaining distance.
    CHECK_EQ(ElasticAdjustStep(800, 1, 200, 0), 4);
    CHECK_EQ(ElasticAdjustStep(-800, 2, 200, -4), -12);
    CHECK_EQ(ElasticAdjustStep(10, 5, 200, 30), 10);
    CHECK_EQ(ElasticAdjustStep(-10, 5, 200, -30), -10);
    CHECK_EQ(ElasticAdjustStep(800, 0, 200, 0), 0);
    CHECK_EQ(ElasticAdjustStep(800, 3, 0, 0), 0);
}

// UiAutoAddLine (0x00286618 / 0x00286874 / 0x0028692c) against a fake IGDT
// fit: every wchar is 10 px wide and the text id is the width in wchars.
static int FakeFit(unsigned id, IgdtTextFit* fit) {
    unsigned n = 0;
    while (fit->text[n] != 0) ++n;
    const bool cut = n > id;
    if (cut) n = id;
    fit->count = (uint8_t)n;
    fit->width = (uint16_t)(n * 10);
    fit->font = (uint8_t)((fit->font & 0x7f) | (cut ? 0x80 : 0));
    return 0;
}

static unsigned g_lineId;
static std::vector<IgdtWchar> g_lineText;
static int FakeSetText(unsigned id, const IgdtWchar* text) {
    g_lineId = id;
    g_lineText.clear();
    while (*text != 0) g_lineText.push_back(*text++);
    return 0;
}

static std::vector<IgdtWchar> W(const char* s) {
    std::vector<IgdtWchar> w;
    while (*s) w.push_back((unsigned char)*s++);
    w.push_back(0);
    return w;
}

static bool LineIs(const char* s) {
    const std::vector<IgdtWchar> w = W(s);
    return g_lineText.size() + 1 == w.size() && std::equal(g_lineText.begin(), g_lineText.end(), w.begin());
}

static UiAutoAddLine* NewSplitter() {
    // As VMultiTextCtrl's ctor (0x002e2e28): separator '\n', wrap at ' '.
    UiAutoAddLine* s = new UiAutoAddLine(FakeFit, FakeSetText);
    const IgdtWchar sep = '\n';
    s->SetSeparators(1, &sep);
    s->SetWordWrap(true, ' ');
    return s;
}

static void test_auto_add_line_wraps_at_spaces() {
    UiAutoAddLine* s = NewSplitter();
    const std::vector<IgdtWchar> t = W("abc def ghi");
    s->Split(&t[0], 6);
    CHECK_EQ((int)s->GetLineCount(), 3);
    CHECK_EQ((int)s->GetLineStart(0), 0);
    CHECK_EQ((int)s->GetLineStart(1), 4);
    CHECK_EQ((int)s->GetLineStart(2), 8);
    CHECK_EQ((int)s->GetLine(0).fit, 6);
    CHECK_EQ((int)s->GetLine(0).len, 4);   // "abc " keeps its space
    CHECK_EQ((int)s->GetLine(0).width, 60);
    CHECK_EQ((int)s->GetLine(2).len, 3);
    s->SetLineText(0x45, 0, false);
    CHECK_EQ(g_lineId, 0x45u);
    CHECK(LineIs("abc "));
    s->SetLineText(0x45, 2, true);         // last line: "..."
    CHECK(LineIs("ghi..."));
    s->SetLineText(0x45, 1, true);         // not the last line
    CHECK(LineIs("def "));
    delete s;
}

static void test_auto_add_line_separator_and_space_at_cut() {
    UiAutoAddLine* s = NewSplitter();
    const std::vector<IgdtWchar> t = W("ab\ncd");
    s->Split(&t[0], 20);
    CHECK_EQ((int)s->GetLineCount(), 2);
    CHECK_EQ((int)s->GetLine(0).len, 2);
    CHECK_EQ((int)s->GetLineStart(1), 3);   // past the separator
    s->SetLineText(1, 1, false);
    CHECK(LineIs("cd"));
    // A space right at the cut ends the line and is skipped.
    const std::vector<IgdtWchar> u = W("abc def");
    s->Split(&u[0], 3);
    CHECK_EQ((int)s->GetLineCount(), 2);
    CHECK_EQ((int)s->GetLine(0).len, 3);
    CHECK_EQ((int)s->GetLineStart(1), 4);
    delete s;
}

static void test_auto_add_line_long_and_non_ascii_words() {
    UiAutoAddLine* s = NewSplitter();
    // No space before the cut: the line is cut at the fit.
    const std::vector<IgdtWchar> t = W("abcdefgh");
    s->Split(&t[0], 3);
    CHECK_EQ((int)s->GetLineCount(), 3);
    CHECK_EQ((int)s->GetLine(0).len, 3);
    CHECK_EQ((int)s->GetLineStart(2), 6);
    // "ab " then three CJK characters, cut after five: the word after the
    // space is not ASCII, so the line ends after its last CJK character.
    IgdtWchar cjk[] = {'a', 'b', ' ', 0x4e2d, 0x6587, 0x5b57, 0};
    s->Split(cjk, 5);
    CHECK_EQ((int)s->GetLineCount(), 2);
    CHECK_EQ((int)s->GetLine(0).len, 5);
    CHECK_EQ((int)s->GetLineStart(1), 5);
    delete s;
}

static void test_auto_add_line_caps_lines_and_buffer() {
    UiAutoAddLine* s = NewSplitter();
    std::vector<IgdtWchar> t(250, 'x');
    t.push_back(0);
    s->Split(&t[0], 1);
    CHECK_EQ((int)s->GetLineCount(), 200);   // the rest is dropped
    CHECK_EQ((int)s->GetLineStart(199), 199);
    // A 150-wchar line is cut to the 100-wchar buffer (stock overruns it).
    std::vector<IgdtWchar> u(150, 'y');
    u.push_back(0);
    s->Split(&u[0], 200);
    CHECK_EQ((int)s->GetLine(0).len, 150);
    s->SetLineText(0, 0, false);
    CHECK_EQ((int)g_lineText.size(), 99);
    s->SetLineText(0, 0, true);
    CHECK_EQ((int)g_lineText.size(), 99);    // 96 + "..."
    CHECK_EQ(g_lineText[98], (IgdtWchar)'.');
    // An empty text has no lines.
    const IgdtWchar empty = 0;
    s->Split(&empty, 10);
    CHECK_EQ((int)s->GetLineCount(), 0);
    delete s;
}

static void test_auto_add_line_is_english_word() {
    const IgdtWchar ascii[] = {'a', ' ', '~'};
    const IgdtWchar mixed[] = {'a', 0xe9};
    CHECK(UiAutoAddLine::IsEnglishWord(0, 3));
    CHECK(UiAutoAddLine::IsEnglishWord(ascii, 0));
    CHECK(UiAutoAddLine::IsEnglishWord(ascii, 3));
    CHECK(!UiAutoAddLine::IsEnglishWord(mixed, 2));
    CHECK(UiAutoAddLine::IsEnglishWord(mixed, 1));
}

static void test_multi_text_distribute() {
    // VMultiTextCtrl::SetText (0x002e3140) over three texts.
    MultiTextPlan p = MultiTextDistribute(0, 3);   // empty text: clear all
    CHECK_EQ(p.line_texts, 0);
    CHECK_EQ(p.rest_text, -1);
    p = MultiTextDistribute(1, 3);                 // one line: whole text to text 0
    CHECK_EQ(p.line_texts, 0);
    CHECK_EQ(p.rest_text, 0);
    p = MultiTextDistribute(2, 3);                 // a line per text, text 2 cleared
    CHECK_EQ(p.line_texts, 2);
    CHECK_EQ(p.rest_text, -1);
    p = MultiTextDistribute(5, 3);                 // texts 0-1 lines, text 2 the rest
    CHECK_EQ(p.line_texts, 2);
    CHECK_EQ(p.rest_text, 2);
    p = MultiTextDistribute(4, 1);                 // a single text gets everything
    CHECK_EQ(p.line_texts, 0);
    CHECK_EQ(p.rest_text, 0);
}

static void test_sound_back_after_source_change() {
    for (int mode = 1; mode <= 9; ++mode) {
        CHECK(!VSoundSetupData::BackToSource(false, false, mode)); // EE stays beneath E6.
        CHECK_EQ(VSoundSetupData::BackToSource(true, false, mode), mode <= 2);
        CHECK_EQ(VSoundSetupData::BackToSource(false, true, mode), mode >= 3 && mode <= 8);
    }
}

static void test_pushup_visibility() {
    CHECK(ClearMediaPushUpOnVisibility(false, true));
    CHECK(!ClearMediaPushUpOnVisibility(true, true));
    CHECK(!ClearMediaPushUpOnVisibility(false, false));
    CHECK(!ClearMediaPushUpOnVisibility(true, false));
}

static void test_dropdown_scroll_offset() {
    // VDropdownCtrl::ShowDropDown (0x002dfe7c), 68 px rows.
    CHECK_EQ(DropdownScrollOffset(2, 0x44, 0, 0x19b, 4 * 0x44), 0x88);   // fits: 136 <= 411 - 272
    CHECK_EQ(DropdownScrollOffset(5, 0x44, 0, 0x19b, 6 * 0x44), 3);      // clamped to 411 - 408
    CHECK_EQ(DropdownScrollOffset(0, 0x44, 0x44, 0x19b, 2 * 0x44), 0);   // never below 0
    CHECK_EQ(DropdownScrollOffset(9, 0x44, 0, 0x88, 4 * 0x44), -0x88);   // all rows fit: negative
}

static void test_list_scroll_math() {
    // Scrollbar::SetStartIndex (0x002e292c): start clamped to [0, count - visible].
    CHECK_EQ(ListScrollTo(0, 20, 6), 0);    // first
    CHECK_EQ(ListScrollTo(14, 20, 6), 14);  // last full page
    CHECK_EQ(ListScrollTo(19, 20, 6), 14);  // over-scroll
    CHECK_EQ(ListScrollTo(-1, 20, 6), 0);   // negative
    CHECK_EQ(ListScrollTo(3, 4, 6), 0);     // count < visible
    CHECK_EQ(ListScrollTo(0, 6, 6), 0);     // count == visible
}

static void test_scroll_indicator_pos() {
    // Station list (0xfb) scrollbar, built at 0x0016eef4: the indicator is
    // scene node 0x410000a4 at y 117, 55 high; Slider(ind, ., 0x2d2, 0x75, 0,
    // 0xf9) gives it a 249-pixel range, so the track is 249 + 55 = 304 high. Offsets from
    // Scrollbar::CalcIndicatorPos (0x002e2300): range * first / (count - visible).
    const int kTrackH = 0xf9 + 55;
    const int kIndH = 55;
    CHECK_EQ(ScrollIndicatorPos(0, 20, 6, kTrackH, kIndH), 0);     // top
    CHECK_EQ(ScrollIndicatorPos(14, 20, 6, kTrackH, kIndH), 249);  // bottom
    CHECK_EQ(ScrollIndicatorPos(7, 20, 6, kTrackH, kIndH), 124);   // middle: 249 * 7 / 14 = 124.5
    // The list fits: no offset (stock leaves the indicator where it is).
    CHECK_EQ(ScrollIndicatorPos(0, 6, 6, kTrackH, kIndH), 0);
    CHECK_EQ(ScrollIndicatorPos(0, 3, 6, kTrackH, kIndH), 0);
}

static void test_scroll_index_from_drag() {
    // Station list scrollbar: a 249-pixel slider range, 20 stations, 6 shown.
    CHECK_EQ(ScrollIndexFromDrag(0, 249, 20, 6, 1), 0);
    CHECK_EQ(ScrollIndexFromDrag(249, 249, 20, 6, 1), 14);   // bottom
    CHECK_EQ(ScrollIndexFromDrag(124, 249, 20, 6, 1), 6);    // 14 * 124 / 249 = 6.97, truncated
    CHECK_EQ(ScrollIndexFromDrag(400, 249, 20, 6, 1), 14);   // past the bottom: clamped
    // Step rounding: 14 * 140 / 249 = 7; up only when the remainder exceeds step / 2.
    CHECK_EQ(ScrollIndexFromDrag(140, 249, 20, 6, 2), 6);
    CHECK_EQ(ScrollIndexFromDrag(140, 249, 20, 6, 4), 8);
    CHECK_EQ(ScrollIndexFromDrag(140, 249, 20, 6, 0), 7);    // no step: no rounding
    CHECK_EQ(ScrollIndexFromDrag(140, 0, 20, 6, 1), 0);      // empty range
    CHECK_EQ(ScrollIndexFromDrag(140, 249, 6, 6, 1), 0);     // list fits
}

static void test_list_elem_scrollbar_width() {
    // ListElem::OnScrollBarDisplayed (0x002d27b0): the row width per list
    // element type with / without the scrollbar; -1 keeps the width.
    CHECK_EQ(ListElemScrollbarWidth(0, true), 685);
    CHECK_EQ(ListElemScrollbarWidth(0, false), 756);
    CHECK_EQ(ListElemScrollbarWidth(1, true), 685);
    CHECK_EQ(ListElemScrollbarWidth(1, false), 758);
    CHECK_EQ(ListElemScrollbarWidth(2, false), 756);
    CHECK_EQ(ListElemScrollbarWidth(3, false), 758);
    CHECK_EQ(ListElemScrollbarWidth(4, true), 342);
    CHECK_EQ(ListElemScrollbarWidth(5, false), 379);
    CHECK_EQ(ListElemScrollbarWidth(6, true), -1);
    CHECK_EQ(ListElemScrollbarWidth(8, false), -1);
    CHECK_EQ(ListElemScrollbarWidth(9, true), 248);
    CHECK_EQ(ListElemScrollbarWidth(9, false), 319);
    CHECK_EQ(ListElemScrollbarWidth(10, true), 685);
    CHECK_EQ(ListElemScrollbarWidth(11, true), 635);
    CHECK_EQ(ListElemScrollbarWidth(11, false), 712);
    CHECK_EQ(ListElemScrollbarWidth(12, true), -1);
    CHECK_EQ(ListElemScrollbarWidth(13, false), 756);
    CHECK_EQ(ListElemScrollbarWidth(14, true), -1);
    CHECK_EQ(ListElemScrollbarWidth(-1, true), -1);
}

static void test_static_list_row_types() {
    const int rows[] = {0, 1, 2, 3, 5, 8, 9, 10, 11, 12, 13};
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        CHECK(ListTypeAddsRow(rows[i]));
        CHECK(!ListTypeAddsColumn(rows[i]));
    }
    const int cols[] = {4, 6, 7};
    for (size_t i = 0; i < sizeof(cols) / sizeof(cols[0]); ++i) {
        CHECK(!ListTypeAddsRow(cols[i]));
        CHECK(ListTypeAddsColumn(cols[i]));
    }
    CHECK(!ListTypeAddsRow(14));
    CHECK(!ListTypeAddsColumn(14));
    CHECK(!ListTypeAddsRow(-1));
    CHECK(!ListTypeAddsColumn(-1));
}

static void test_static_list_layout_and_height() {
    // A full-width row, two side-by-side cells, then another row (gap 2).
    const ListRowGeom rows[] = {{0, 700, 50, true}, {4, 100, 30, true}, {4, 120, 30, true}, {0, 700, 40, true}};
    int x[4], y[4];
    StaticListLayout(rows, 4, 2, x, y);
    CHECK_EQ(x[0], 0);
    CHECK_EQ(y[0], 0);
    CHECK_EQ(x[1], 0);
    CHECK_EQ(y[1], 52);
    CHECK_EQ(x[2], 100);
    CHECK_EQ(y[2], 52);
    // Stock places the row after the cells at the cells' running x.
    CHECK_EQ(x[3], 220);
    CHECK_EQ(y[3], 52);
    // Cells add no height; rows add height + gap.
    CHECK_EQ(StaticListEntireHeight(rows, 4, 2), 94);
    CHECK_EQ(StaticListEntireHeight(rows, 0, 2), 0);
}

static void test_static_list_item_y_skips_hidden_rows() {
    const ListRowGeom rows[] = {{0, 700, 50, true}, {0, 700, 60, false}, {0, 700, 40, true}};
    CHECK_EQ(StaticListItemY(rows, 3, 0, 2), 0);
    CHECK_EQ(StaticListItemY(rows, 3, 1, 2), 52);
    CHECK_EQ(StaticListItemY(rows, 3, 2, 2), 52);
}

static void test_static_list_on_view() {
    // Main page push-up: two 61-pixel rows in a 122-pixel list.
    const ListRowGeom rows[] = {{0, 279, 61, true}, {0, 279, 61, true}, {0, 279, 61, true}, {0, 279, 61, true}};
    CHECK_EQ(StaticListFirstOnView(rows, 4, 0, 0), 0);
    CHECK_EQ(StaticListFirstOnView(rows, 4, 1, 0), 1);   // one pixel up: off the view
    CHECK_EQ(StaticListFirstOnView(rows, 4, 61, 0), 1);
    CHECK_EQ(StaticListFirstOnView(rows, 4, 62, 0), 2);
    CHECK_EQ(StaticListFirstOnView(rows, 4, 1000, 0), 4);
    CHECK_EQ(StaticListLastOnView(rows, 4, 0, 122, 0), 2);
    CHECK_EQ(StaticListLastOnView(rows, 4, 0, 123, 0), 3);
    CHECK_EQ(StaticListLastOnView(rows, 4, 3, 122, 0), 4);
    CHECK_EQ(StaticListLastOnView(rows, 4, 4, 122, 0), 4);
    CHECK_EQ(StaticListLastOnView(rows, 4, 1, 0, 0), 1);   // empty view: first
    CHECK(StaticListIsOnTheView(61, 0, 122, 0));
    CHECK(!StaticListIsOnTheView(122, 0, 122, 0));
    CHECK(StaticListIsOnTheView(122, 0, 122, 2));
    CHECK(!StaticListIsOnTheView(-1, 0, 122, 0));
}

static void test_static_list_end_scroll() {
    int out = -1;
    CHECK(StaticListEndScroll(1000, 411, 700, 2, &out));
    CHECK_EQ(out, 587);
    CHECK(!StaticListEndScroll(1000, 411, 500, 2, &out));
    CHECK(StaticListEndScroll(1000, 408, 700, 2, &out));
    CHECK_EQ(out, 592);
    CHECK(!StaticListEndScroll(1000, 408, 592, 2, &out));
    CHECK(!StaticListEndScroll(1000, 122, 990, 0, &out));
}

static void test_presets_bar_slot_guard() {
    // Review Focus 5: an Item missing from the bar's hash yields -1, which
    // stock uses as a QVector index (reading the vector header). The guard
    // rejects it and anything past the end.
    CHECK(!PresetsBarSlotValid(-1, 15));
    CHECK(PresetsBarSlotValid(0, 15));
    CHECK(PresetsBarSlotValid(14, 15));
    CHECK(!PresetsBarSlotValid(15, 15));
    CHECK(!PresetsBarSlotValid(0, 0));
}

static void test_presets_bar_index_bounds() {
    // Main page presets: first button at x 26, buttons 150 apart (scene 0x40102d9d).
    const int kBarX = 26, kSlotW = 150, kSlots = 6;
    CHECK_EQ(PresetsBarIndexAt(kBarX - 1, kBarX, kSlotW, kSlots), -1);              // left of the bar
    CHECK_EQ(PresetsBarIndexAt(kBarX, kBarX, kSlotW, kSlots), 0);
    CHECK_EQ(PresetsBarIndexAt(kBarX + 6 * kSlotW - 1, kBarX, kSlotW, kSlots), 5);   // last pixel of slot 5
    CHECK_EQ(PresetsBarIndexAt(kBarX + 6 * kSlotW, kBarX, kSlotW, kSlots), -1);      // past it
    CHECK_EQ(PresetsBarIndexAt(100, kBarX, 0, kSlots), -1);                          // no slot width
}

// SliderEngineCore with fake timers, field access for the maths tests and a
// recording callback.
namespace {

using STDPlusLogicalControlLibrary::SliderEngineCallback;
using STDPlusLogicalControlLibrary::SliderEngineCore;
using STDPlusLogicalControlLibrary::SliderPoint;

struct RecordingCallback : public SliderEngineCallback {
    int32_t last_pos, pos_calls, last_index, index_calls, hold_calls, stop_calls, request_result;
    int32_t req_start, req_count, req_index, req_calls;
    // Every request as (start, count, index) triples.
    std::vector<int32_t> reqs;
    int32_t stop_count, stop_index;
    RecordingCallback()
        : last_pos(0), pos_calls(0), last_index(-1), index_calls(0), hold_calls(0), stop_calls(0),
          request_result(0), req_start(0), req_count(0), req_index(0), req_calls(0), stop_count(0),
          stop_index(0) {}
    virtual int32_t OnSliderPos(int32_t pos) { last_pos = pos; ++pos_calls; return 0; }
    virtual int32_t OnSliderIndex(int32_t index) { last_index = index; ++index_calls; return 0; }
    virtual int32_t OnSliderRefresh(int32_t) { return 0; }
    virtual int32_t OnSliderRequestItems(int32_t start, int32_t count, int32_t index) {
        req_start = start;
        req_count = count;
        req_index = index;
        ++req_calls;
        reqs.push_back(start);
        reqs.push_back(count);
        reqs.push_back(index);
        return request_result;
    }
    virtual int32_t OnSliderHold(int32_t) { ++hold_calls; return 0; }
    virtual int32_t OnSliderStop(int32_t count, int32_t index) {
        stop_count = count;
        stop_index = index;
        ++stop_calls;
        return 0;
    }
    // True when (start, count, index) was requested at position n.
    bool RequestAt(size_t n, int32_t start, int32_t count, int32_t index) const {
        return 3 * n + 2 < reqs.size() && reqs[3 * n] == start && reqs[3 * n + 1] == count && reqs[3 * n + 2] == index;
    }
};

struct TestEngine : public SliderEngineCore {
    int32_t started, killed;
    // The press / release clock (microseconds).
    int32_t now_us;
    TestEngine() : started(0), killed(0), now_us(0) {}
    void SetOffset(int32_t off) { m_offset = off; }
    void SetIndexField(int32_t index) { m_index = index; }
    int32_t Timer() const { return m_timer; }

protected:
    virtual int32_t StartTimer(int32_t interval_ms) {
        CHECK_EQ(interval_ms, 120);
        ++started;
        return 7;
    }
    virtual void KillTimer(int32_t id) {
        CHECK_EQ(id, 7);
        ++killed;
    }
    virtual void GetTime(struct timeval* tv) {
        tv->tv_sec = now_us / 1000000;
        tv->tv_usec = now_us % 1000000;
    }
};

// Windowed setup: 30 items of 50 px, 4 visible, rect (0, 0, 300, 200).
void SetupWindow(TestEngine& e, RecordingCallback* cb) {
    const int32_t rect[4] = {0, 0, 300, 200};
    e.Setup(4, 0, 30, 50, 0, 0, rect, cb);
}

// Ticks until the engine reports nothing more to do (at most 500).
int32_t TickToRest(TestEngine& e) {
    int32_t ticks = 0;
    while (e.Tick() != 0 && ticks < 500) ++ticks;
    return ticks;
}

// StaticList's setup: 10 lines of 50 px, 4 visible, rect (100, 50, 300, 200).
void SetupWhole(TestEngine& e, RecordingCallback* cb, int32_t wrap) {
    const int32_t rect[4] = {100, 50, 300, 200};
    e.Setup(4, 0, 10, 50, 1, wrap, rect, cb);
}

SliderPoint Pt(int32_t x, int32_t y) {
    SliderPoint p;
    p.x = x;
    p.y = y;
    return p;
}

} // namespace

static void test_slider_timeval_diff() {
    // 0x002c33ac: borrow across the second; a later `from` gives zero.
    struct timeval a, b, out;
    a.tv_sec = 1;
    a.tv_usec = 900000;
    b.tv_sec = 3;
    b.tv_usec = 100000;
    SliderEngineCore::TimevalDiff(&out, &a, &b);
    CHECK_EQ((int)out.tv_sec, 1);
    CHECK_EQ((int)out.tv_usec, 200000);
    SliderEngineCore::TimevalDiff(&out, &b, &a);
    CHECK_EQ((int)out.tv_sec, 0);
    CHECK_EQ((int)out.tv_usec, 0);
    b.tv_sec = 1;
    b.tv_usec = 800000;
    SliderEngineCore::TimevalDiff(&out, &a, &b);
    CHECK_EQ((int)out.tv_sec, 0);
    CHECK_EQ((int)out.tv_usec, 0);
}

static void test_slider_normalize_index() {
    // 0x002c353c: clamp to the last full page, or wrap around.
    TestEngine e;
    SetupWhole(e, 0, 0);
    CHECK_EQ(e.NormalizeIndex(3), 3);
    CHECK_EQ(e.NormalizeIndex(8), 6);
    CHECK_EQ(e.NormalizeIndex(-2), 0);
    TestEngine w;
    SetupWhole(w, 0, 1);
    CHECK_EQ(w.NormalizeIndex(-1), 9);
    CHECK_EQ(w.NormalizeIndex(12), 2);
    CHECK_EQ(w.NormalizeIndex(8), 8);
}

static void test_slider_is_inside() {
    // 0x002c35c0: x over the rect width, y over the visible lines only.
    TestEngine e;
    SetupWhole(e, 0, 0);
    SliderPoint p = Pt(100, 50);
    CHECK(e.IsInside(&p));
    p = Pt(399, 249);
    CHECK(e.IsInside(&p));
    p = Pt(400, 100);
    CHECK(!e.IsInside(&p));
    p = Pt(99, 100);
    CHECK(!e.IsInside(&p));
    p = Pt(200, 250);
    CHECK(!e.IsInside(&p));
    p = Pt(200, 49);
    CHECK(!e.IsInside(&p));
}

static void test_slider_line_shift() {
    // 0x002c34c0: whole lines scrolled, one more within a line of the top.
    TestEngine e;
    SetupWhole(e, 0, 0);
    e.SetOffset(120);
    e.UpdateLineShift();
    CHECK_EQ(e.GetLineShift(), -2);
    e.SetOffset(30);
    e.UpdateLineShift();
    CHECK_EQ(e.GetLineShift(), -1);
    e.SetIndexField(1);
    e.UpdateLineShift();
    CHECK_EQ(e.GetLineShift(), 0);
    e.SetOffset(-130);
    e.UpdateLineShift();
    CHECK_EQ(e.GetLineShift(), 2);
}

static void test_slider_set_start_index_clamps() {
    // 0x002c6080, whole list: clamp to the last page, -1 keeps the index,
    // out of range does nothing.
    RecordingCallback cb;
    TestEngine e;
    SetupWhole(e, &cb, 0);
    CHECK_EQ(e.SetStartIndex(8), 0);
    CHECK_EQ(e.GetIndex(), 6);
    CHECK_EQ(e.GetContentY(), 50 - 6 * 50);
    CHECK_EQ(cb.last_pos, 50 - 6 * 50);
    CHECK_EQ(cb.last_index, 6);
    CHECK_EQ(cb.req_start, 0);
    CHECK_EQ(cb.req_count, 10);
    const int32_t calls = cb.pos_calls;
    CHECK_EQ(e.SetStartIndex(10), 0);
    CHECK_EQ(e.SetStartIndex(-2), 0);
    CHECK_EQ(cb.pos_calls, calls);
    CHECK_EQ(e.SetStartIndex(-1), 0);
    CHECK_EQ(e.GetIndex(), 6);
    CHECK_EQ(e.SetStartIndex(2), 0);
    CHECK_EQ(e.GetContentY(), 50 - 2 * 50);

    // Windowed: a three-page window around the index, cut at the end; a
    // callback that is not ready leaves the engine alone.
    RecordingCallback wcb;
    TestEngine w;
    const int32_t rect[4] = {0, 0, 300, 200};
    w.Setup(4, 0, 10, 50, 0, 0, rect, &wcb);
    CHECK_EQ(w.GetContentY(), -200);
    CHECK_EQ(w.SetStartIndex(5), 0);
    CHECK_EQ(wcb.req_start, 1);
    CHECK_EQ(wcb.req_count, 9);
    CHECK_EQ(wcb.req_index, 5);
    CHECK_EQ(w.GetIndex(), 5);
    CHECK_EQ(w.SetStartIndex(1), 0);
    CHECK_EQ(wcb.req_start, -3);
    CHECK_EQ(wcb.req_count, 9);
    wcb.request_result = 1;
    CHECK_EQ(w.SetStartIndex(3), 1);
    CHECK_EQ(w.GetIndex(), 1);

    // No scroll range (all lines visible): nothing happens.
    TestEngine s;
    s.Setup(4, 0, 4, 50, 1, 0, rect, &wcb);
    CHECK_EQ(s.SetStartIndex(0), 0);
    CHECK_EQ(s.GetIndex(), 0);
}

static void test_slider_tap_and_hold_timer() {
    // 0x002c37bc: a press inside starts the 120 ms hold timer; a release
    // without a drag reports a tap and kills it.
    RecordingCallback cb;
    TestEngine e;
    SetupWhole(e, &cb, 0);
    SliderPoint p = Pt(200, 100);
    CHECK_EQ(e.TouchScreenEvent(3, &p), 0);
    CHECK_EQ(e.started, 1);
    CHECK_EQ(e.Timer(), 7);
    p = Pt(200, 105);
    CHECK_EQ(e.TouchScreenEvent(4, &p), 0);
    CHECK_EQ(e.TouchScreenEvent(5, &p), (int)STDPlusLogicalControlLibrary::kSliderTouchTapTimer);
    CHECK_EQ(e.killed, 1);
    CHECK_EQ(e.Timer(), 0);
    // Held: the timer fires, then the release is a plain tap.
    p = Pt(200, 100);
    e.TouchScreenEvent(3, &p);
    e.OnHoldTimer();
    CHECK_EQ(cb.hold_calls, 1);
    CHECK_EQ(e.TouchScreenEvent(5, &p), (int)STDPlusLogicalControlLibrary::kSliderTouchTap);
    // Outside the rect, or nothing to scroll: ignored.
    p = Pt(50, 100);
    CHECK_EQ(e.TouchScreenEvent(3, &p), 0);
    CHECK_EQ(e.started, 2);
    TestEngine s;
    const int32_t rect[4] = {100, 50, 300, 200};
    s.Setup(4, 0, 4, 50, 1, 0, rect, &cb);
    p = Pt(200, 100);
    CHECK_EQ(s.TouchScreenEvent(3, &p), 0);
    CHECK_EQ(s.started, 0);
    CHECK_EQ(s.TouchScreenEvent(5, &p), 0);
}

static void test_slider_drag_settles_on_a_line() {
    // Drag up by 130 px and release: the list follows, then settles on the
    // nearest line.
    RecordingCallback cb;
    TestEngine e;
    SetupWhole(e, &cb, 0);
    SliderPoint p = Pt(200, 200);
    e.TouchScreenEvent(3, &p);
    p = Pt(200, 170);
    e.TouchScreenEvent(4, &p);
    CHECK(e.GetState() & STDPlusLogicalControlLibrary::kSliderDragging);
    CHECK_EQ(e.killed, 1);
    p = Pt(200, 70);
    e.TouchScreenEvent(4, &p);
    for (int i = 0; i < 20; ++i) e.Tick();
    // The content follows the finger.
    CHECK_EQ(e.GetContentY(), 50 - 130);
    e.TouchScreenEvent(5, &p);
    CHECK(TickToRest(e) < 500);
    // 2.6 lines rounds to 3: the content top settles on line 3.
    CHECK_EQ(cb.stop_calls, 1);
    CHECK_EQ(e.GetIndex(), 3);
    CHECK_EQ(e.GetContentY(), 50 - 3 * 50);
    CHECK_EQ(cb.last_pos, e.GetContentY());
    CHECK_EQ(cb.stop_count, 10);
    CHECK_EQ(cb.stop_index, 3);
}

static void test_slider_whole_fling_coasts_past_the_drag() {
    // Two 75 px moves, one tick each, then release: the list keeps the
    // drag speed and coasts to line 6 (the finger moved 3 lines).
    RecordingCallback cb;
    TestEngine e;
    const int32_t rect[4] = {0, 0, 300, 200};
    e.Setup(4, 0, 30, 50, 1, 0, rect, &cb);
    SliderPoint p = Pt(150, 190);
    e.TouchScreenEvent(3, &p);
    p = Pt(150, 115);
    e.TouchScreenEvent(4, &p);
    e.Tick();
    p = Pt(150, 40);
    e.TouchScreenEvent(4, &p);
    e.Tick();
    CHECK_EQ(e.GetIndex(), 1);
    e.now_us = 100000;
    e.TouchScreenEvent(5, &p);
    CHECK(TickToRest(e) < 500);
    CHECK_EQ(e.GetIndex(), 6);
    CHECK_EQ(e.GetContentY(), -300);
    CHECK_EQ(cb.stop_index, 6);
    // Whole mode always asks for the full list.
    CHECK_EQ(cb.req_start, 0);
    CHECK_EQ(cb.req_count, 30);
    CHECK_EQ(cb.req_index, 6);
}

static void test_slider_window_drag_requests_follow_the_index() {
    // Windowed (0x002c468c / 0x002c5958 / 0x002c5598): the window is the
    // page above the index plus two pages, the content sits one page above
    // the rect. A slow 130 px drag from index 10 walks the index to 12 with
    // the same window, the settle snaps to 13 and LoadAround re-centres the
    // window on it.
    RecordingCallback cb;
    TestEngine e;
    SetupWindow(e, &cb);
    CHECK_EQ(e.GetContentY(), -200);
    CHECK_EQ(e.SetStartIndex(10), 0);
    CHECK(cb.RequestAt(0, 6, 12, 10));
    SliderPoint p = Pt(150, 190);
    e.TouchScreenEvent(3, &p);
    for (int i = 1; i <= 10; ++i) {
        p = Pt(150, 190 - 13 * i);
        e.TouchScreenEvent(4, &p);
        e.Tick();
    }
    CHECK_EQ(e.GetIndex(), 12);
    CHECK_EQ(e.GetContentY(), -327);
    CHECK_EQ(cb.req_start, 6);
    CHECK_EQ(cb.req_count, 12);
    CHECK_EQ(cb.req_index, 12);
    e.now_us = 600000;
    e.TouchScreenEvent(5, &p);
    CHECK(TickToRest(e) < 500);
    CHECK_EQ(e.GetIndex(), 13);
    CHECK_EQ(e.GetContentY(), -200);
    CHECK_EQ(cb.req_start, 9);
    CHECK_EQ(cb.req_count, 12);
    CHECK_EQ(cb.req_index, 13);
    CHECK_EQ(cb.stop_count, 30);
    CHECK_EQ(cb.stop_index, 13);
}

// A 150 px flick from index 10 in two moves, released after hold_us.
static void RunWindowFling(int32_t hold_us, RecordingCallback* cb, TestEngine* e) {
    SetupWindow(*e, cb);
    e->SetStartIndex(10);
    SliderPoint p = Pt(150, 190);
    e->TouchScreenEvent(3, &p);
    p = Pt(150, 115);
    e->TouchScreenEvent(4, &p);
    e->Tick();
    p = Pt(150, 40);
    e->TouchScreenEvent(4, &p);
    e->Tick();
    CHECK_EQ(e->GetIndex(), 11);
    e->now_us = hold_us;
    e->TouchScreenEvent(5, &p);
}

static void test_slider_window_fling_restarts_from_the_jump_target() {
    // STOCK-QUIRK (0x002c5958): a flick that runs past the loaded window
    // re-centres it on jump_target * (count - lines) / jump_total, and the
    // jump fields keep their Setup values (0 / 0xb0) until a JumpTo. The
    // first coast tick therefore loads around index 0; the coast then walks
    // down from there to the end of the list.
    RecordingCallback cb;
    TestEngine e;
    // 150 px in 0.1 s: a fling at the maximum speed.
    RunWindowFling(100000, &cb, &e);
    const size_t before = cb.reqs.size() / 3;
    e.Tick();
    CHECK(before > 0);
    CHECK(cb.RequestAt(before, -4, 8, 0));
    CHECK_EQ(e.GetIndex(), 0);
    CHECK(TickToRest(e) < 500);
    CHECK_EQ(e.GetIndex(), 26);
    CHECK_EQ(e.GetContentY(), -200);
    CHECK_EQ(cb.req_start, 22);
    CHECK_EQ(cb.req_count, 8);
    CHECK_EQ(cb.stop_index, 26);
}

static void test_slider_window_fling_zero_hold_saturates() {
    // STOCK-QUIRK: a release in the same microsecond as the press (hold 0)
    // saturates the fling speed to INT_MAX, and the first coast tick's
    // 32-bit multiply (v * 850) wraps it to the minimum speed: the list
    // creeps one line on instead of flinging to the end like the 0.1 s
    // flick above.
    RecordingCallback cb;
    TestEngine e;
    RunWindowFling(0, &cb, &e);
    CHECK(TickToRest(e) < 500);
    CHECK_EQ(e.GetIndex(), 12);
    CHECK_EQ(cb.stop_index, 12);
}

static void test_slider_jump_follows_the_scrollbar() {
    // Stock 0x002c641c / 0x002c4ec4: the first JumpTo arms the jump, the next
    // one with another target animates there; the index is
    // target * (count - lines) / total. The jump runs while the scrollbar
    // is held (state stays animating) until Stop.
    for (int32_t mode = 0; mode <= 1; ++mode) {
        RecordingCallback cb;
        TestEngine e;
        const int32_t rect[4] = {0, 0, 300, 200};
        e.Setup(4, 0, 30, 50, mode, 0, rect, &cb);
        e.JumpTo(0, 176);
        CHECK_EQ(e.GetState() & STDPlusLogicalControlLibrary::kSliderJumping, 0u);
        e.JumpTo(88, 176);
        CHECK(e.GetState() & STDPlusLogicalControlLibrary::kSliderJumping);
        CHECK(e.Tick() != 0);
        CHECK_EQ(e.GetIndex(), 13);
        if (mode == 0) {
            // Windowed: the window around 13, content one page up.
            CHECK_EQ(e.GetContentY(), -200);
            CHECK(cb.RequestAt(0, 9, 12, 13));
        } else {
            CHECK_EQ(e.GetContentY(), (4 - 30) * 50 * 88 / 176);
        }
        e.Stop();
        CHECK_EQ(e.GetState() & STDPlusLogicalControlLibrary::kSliderJumping, 0u);
        CHECK_EQ(cb.stop_index, 13);
    }
}

// VMediaBrwListBtnCtrl::updatelistbtndisplay (0x003026cc): icon positions and
// state indices, text x, background (ChangBg 0x00302628) and the text width
// offset per row type (+0xbc) and folder sub type (+0xc0).
static void test_media_brw_list_btn_ctrl() {
    const int first = 0x11, second = 2;   // the ctor defaults (+0xc8 / +0xc4)
    // Type 0, sub 0: first icon at the left edge, second icon parked.
    MediaBrwListBtnLayout l = MediaBrwListBtnLayoutFor(0, 0, first, second);
    CHECK(l.valid);
    CHECK(l.icons[kMediaFirstIconNormal].move);
    CHECK_EQ(l.icons[kMediaFirstIconNormal].x, 0x10);
    CHECK_EQ(l.icons[kMediaFirstIconNormal].y, 0x10);
    CHECK(l.icons[kMediaFirstIconNormal].set_index);
    CHECK_EQ(l.icons[kMediaFirstIconNormal].index, first);
    CHECK_EQ(l.icons[kMediaFirstIconPressed].x, 0x10);
    CHECK_EQ(l.icons[kMediaFirstIconPressed].y, -14);
    CHECK_EQ(l.icons[kMediaFirstIconDisabled].y, 0x10);
    for (int i = kMediaSecondIconNormal; i <= kMediaSecondIconDisabled; ++i) {
        CHECK(l.icons[i].move);
        CHECK_EQ(l.icons[i].x, 1000);
        CHECK_EQ(l.icons[i].y, 0);
        CHECK(!l.icons[i].set_index);
    }
    CHECK(l.move_text);
    CHECK_EQ(l.text_x, 0x47);
    CHECK_EQ(l.bg, 0);
    CHECK_EQ(l.width_offset, -55);
    // Type 0, sub 1 / 2: second icon instead; sub 1 takes the narrow background.
    l = MediaBrwListBtnLayoutFor(0, 1, first, second);
    CHECK_EQ(l.icons[kMediaFirstIconNormal].x, 1000);
    CHECK(!l.icons[kMediaFirstIconNormal].set_index);
    CHECK_EQ(l.icons[kMediaSecondIconPressed].x, 0x10);
    CHECK_EQ(l.icons[kMediaSecondIconPressed].y, 0x10);
    CHECK_EQ(l.icons[kMediaSecondIconPressed].index, second);
    CHECK_EQ(l.text_x, 0x47);
    CHECK_EQ(l.bg, 1);
    CHECK_EQ(l.width_offset, -55);
    l = MediaBrwListBtnLayoutFor(0, 2, first, second);
    CHECK_EQ(l.icons[kMediaSecondIconDisabled].x, 0x10);
    CHECK_EQ(l.bg, 0);
    // Type 0, any other sub: only the background and the offset change.
    l = MediaBrwListBtnLayoutFor(0, 7, first, second);
    CHECK(l.valid);
    for (int i = 0; i < kMediaIconCount; ++i) CHECK(!l.icons[i].move);
    CHECK(!l.move_text);
    CHECK_EQ(l.bg, 0);
    CHECK_EQ(l.width_offset, -55);
    // Types 1 / 2: both icons, the first one shifted right; background 1 / 0.
    l = MediaBrwListBtnLayoutFor(1, 0, first, second);
    CHECK_EQ(l.icons[kMediaFirstIconNormal].x, 0x47);
    CHECK_EQ(l.icons[kMediaFirstIconPressed].y, -14);
    CHECK_EQ(l.icons[kMediaSecondIconNormal].x, 0x10);
    CHECK_EQ(l.icons[kMediaSecondIconNormal].index, second);
    CHECK_EQ(l.text_x, 0x7e);
    CHECK_EQ(l.bg, 1);
    CHECK_EQ(l.width_offset, -110);
    l = MediaBrwListBtnLayoutFor(2, 0, first, second);
    CHECK_EQ(l.icons[kMediaFirstIconDisabled].x, 0x47);
    CHECK_EQ(l.text_x, 0x7e);
    CHECK_EQ(l.bg, 0);
    CHECK_EQ(l.width_offset, -110);
    // Type 3: no icons, text at the left edge.
    l = MediaBrwListBtnLayoutFor(3, 0, first, second);
    for (int i = 0; i < kMediaIconCount; ++i) {
        CHECK_EQ(l.icons[i].x, 1000);
        CHECK(!l.icons[i].set_index);
    }
    CHECK_EQ(l.text_x, 0x18);
    CHECK_EQ(l.bg, 0);
    CHECK_EQ(l.width_offset, 0);
    // Any other type: nothing.
    CHECK(!MediaBrwListBtnLayoutFor(4, 0, first, second).valid);
    CHECK(!MediaBrwListBtnLayoutFor(-1, 0, first, second).valid);
}

// IgdtTextItem::ShowGlow(true) layout: the text box of 0x001cb6f4 and the
// glow placement of 0x001cbb70 / 0x001cb82c over the 0x0096a2d4 table.
static void test_text_glow_layout() {
    // Text x: the layout's slack is added for right (1) / centre (2)
    // alignment, then the first glyph's left bearing.
    CHECK(GlowTextX(200, 0x01, 100, 10, true, 2) == 112.0f);
    CHECK(GlowTextX(200, 0x02, 100, 10, true, -1) == 59.0f);
    CHECK(GlowTextX(200, 0xc0, 100, 10, true, 3) == 13.0f);
    CHECK(GlowTextX(200, 0x02, 250, 10, true, 0) == 10.0f);   // wider: no slack
    // STOCK-QUIRK: without glyph metrics the x stays 0.
    CHECK(GlowTextX(200, 0x02, 100, 10, false, 5) == 0.0f);

    // Style 2: left 34, centre 6, right 34, raised 9, inset 24.
    const GlowStyle* st = GlowStyleFor(2);
    CHECK(st != 0);
    CHECK_EQ(st->left_w, 34);
    CHECK_EQ(st->centre_w, 6);
    CHECK_EQ(st->right_w, 34);
    CHECK_EQ(st->raise, 9);
    CHECK_EQ(st->inset, 24);
    CHECK_EQ(GlowStyleFor(3)->raise, 16);
    CHECK_EQ(GlowStyleFor(23)->raise, 10);
    // Narrow text (<= 34 + 34 - 2 * 24): the caps centred, no stretch.
    GlowPlace g = GlowLayout(2, 100.0f, 50.0f, 11.0f);
    CHECK(g.shown);
    CHECK_EQ(g.left_x, 100 - 29);    // (68 - 11 + 1) / 2
    CHECK_EQ(g.centre_x, 100 - 29 + 34);
    CHECK_EQ(g.right_x, 100 - 29 + 34);
    CHECK_EQ(g.y, 41);
    CHECK(g.centre_scale == 0.0f);
    // Wide text: caps inset by 24, the centre stretched over the rest.
    g = GlowLayout(2, 100.0f, 50.0f, 100.0f);
    CHECK_EQ(g.left_x, 76);
    CHECK_EQ(g.centre_x, 110);
    CHECK_EQ(g.right_x, 190);
    CHECK(g.centre_scale == 80.0f / 6.0f);
    // No text: everything scaled to 0.
    CHECK(!GlowLayout(2, 100.0f, 50.0f, 0.0f).shown);
}

int main() {
#ifdef HMI_HAVE_IGDT_TABLES
    RUN_TEST(test_screen_off_countdown);
    RUN_TEST(test_screen_setup_controls);
    RUN_TEST(test_control_creator_finds_appnoconn_and_info_nodes);
    RUN_TEST(test_element_rects);
    RUN_TEST(test_9part_composite_size_updates_runtime);
    RUN_TEST(test_lcr_composite_size_updates_runtime);
    RUN_TEST(test_button_background_parts_move_their_groups);
    RUN_TEST(test_back_and_info_button_nodes);
    RUN_TEST(test_status_line_comes_from_the_page_screens);
    RUN_TEST(test_select_button_nodes);
    RUN_TEST(test_station_list_row_nodes);
    RUN_TEST(test_dynamic_button_nodes);
    RUN_TEST(test_dynamic_item_ids);
    RUN_TEST(test_switcher_nodes);
    RUN_TEST(test_elastic_page_nodes);
    RUN_TEST(test_composite_text_nodes);
    RUN_TEST(test_presets_bar_tags);
    RUN_TEST(test_popup_loading);
    RUN_TEST(test_climate_screen_nodes);
    RUN_TEST(test_system_popup_nodes);
#endif
    RUN_TEST(test_button_touch_state_machine);
    RUN_TEST(test_auto_add_line_wraps_at_spaces);
    RUN_TEST(test_auto_add_line_separator_and_space_at_cut);
    RUN_TEST(test_auto_add_line_long_and_non_ascii_words);
    RUN_TEST(test_auto_add_line_caps_lines_and_buffer);
    RUN_TEST(test_auto_add_line_is_english_word);
    RUN_TEST(test_multi_text_distribute);
    RUN_TEST(test_sound_back_after_source_change);
    RUN_TEST(test_pushup_visibility);
    RUN_TEST(test_dropdown_scroll_offset);
    RUN_TEST(test_composite_parts_lcr_and_uml);
    RUN_TEST(test_list_scroll_math);
    RUN_TEST(test_switcher_indicator_math);
    RUN_TEST(test_elastic_shift_math);
    RUN_TEST(test_scroll_indicator_pos);
    RUN_TEST(test_scroll_index_from_drag);
    RUN_TEST(test_list_elem_scrollbar_width);
    RUN_TEST(test_static_list_row_types);
    RUN_TEST(test_static_list_layout_and_height);
    RUN_TEST(test_static_list_item_y_skips_hidden_rows);
    RUN_TEST(test_static_list_on_view);
    RUN_TEST(test_static_list_end_scroll);
    RUN_TEST(test_presets_bar_index_bounds);
    RUN_TEST(test_presets_bar_slot_guard);
    RUN_TEST(test_slider_timeval_diff);
    RUN_TEST(test_slider_normalize_index);
    RUN_TEST(test_slider_is_inside);
    RUN_TEST(test_slider_line_shift);
    RUN_TEST(test_slider_set_start_index_clamps);
    RUN_TEST(test_slider_tap_and_hold_timer);
    RUN_TEST(test_slider_drag_settles_on_a_line);
    RUN_TEST(test_slider_whole_fling_coasts_past_the_drag);
    RUN_TEST(test_slider_window_drag_requests_follow_the_index);
    RUN_TEST(test_slider_window_fling_restarts_from_the_jump_target);
    RUN_TEST(test_slider_window_fling_zero_hold_saturates);
    RUN_TEST(test_slider_jump_follows_the_scrollbar);
    RUN_TEST(test_media_brw_list_btn_ctrl);
    RUN_TEST(test_text_glow_layout);
    return test_summary();
}
