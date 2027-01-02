// File name is ours; stock name unknown.
// Host tests for the IGDT dynamic runtime (display/igdt/igdt_runtime.h)
// against the generated 5624 scene tables.
#include "display/igdt/igdt_runtime.h"
#include "tests/test_runner.h"

#ifdef HMI_HAVE_IGDT_TABLES
static void test_init_and_mutations() {
    IgdtRuntime rt;
    IgdtRuntimeInit(rt, g_igdtTablesVw);

    // Branch 0x01000045 (VBtnInfo glow on screen 0x04) starts at child 1 in stock .rodata.
    CHECK_EQ(rt.branch[0x45], 1);
    CHECK_EQ(IgdtSetBranch(rt, 0x01000045u, 0), IGDT_OK);
    CHECK_EQ(rt.branch[0x45], 0);
    CHECK(IgdtConsumeDirty(rt));
    CHECK(!IgdtConsumeDirty(rt));

    // State 0x030000be (single App-Connect logo slot) updates cleanly.
    CHECK_EQ(IgdtSetState(rt, 0x030000beu, 2), IGDT_OK);
    CHECK_EQ(rt.state[0xbe], 2);

    // Dynamic tint color on 0x42100284 (vAppNoConnection brand line).
    CHECK_EQ(IgdtSetColor(rt, 0x42100284u, 0xff1e5affu), IGDT_OK);
    CHECK_EQ(rt.dyn_img[0x284].tint, 0xff1e5affu);

    // Dynamic text Y position on 0x45100058 (VInfoTxt on 0x04).
    CHECK_EQ(IgdtSetPosY(rt, 0x45100058u, 0x71), IGDT_OK);
    int16_t x = 0, y = 0;
    CHECK_EQ(IgdtGetPosXY(rt, 0x45100058u, &x, &y), IGDT_OK);
    CHECK_EQ(y, 0x71);

    // Dynamic group touch area (0x40100166 = VBtnInfo).
    CHECK_EQ(IgdtSetTouchArea(rt, 0x40100166u, 0, 396, 800, 84), IGDT_OK);
    IgdtClipRect area = {0, 0, 0, 0};
    CHECK_EQ(IgdtGetTouchArea(rt, 0x40100166u, &area), IGDT_OK);
    CHECK_EQ(area.y, 396);
    CHECK_EQ(area.w, 800);
    CHECK_EQ(area.h, 84);

    // Dynamic scale (3-slice stretch).
    CHECK_EQ(IgdtSetScale(rt, 0x42100284u, 2.5f, 1.0f), IGDT_OK);
    CHECK(rt.dyn_img[0x284].matrix[0] > 2.49f && rt.dyn_img[0x284].matrix[0] < 2.51f);

    // 29-layer screen show/hide: 0x04 -> layer 1, 0xfe -> layer 5.
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0x04), IGDT_OK);
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0xfe), IGDT_OK);
    CHECK_EQ(rt.layers[1], 0x04);
    CHECK_EQ(rt.layers[5], 0xfe);
    CHECK_EQ(IgdtLayerHideScreen(rt, g_igdtTablesVw, 0x04), IGDT_OK);
    CHECK_EQ(rt.layers[1], IGDT_SCREEN_NONE);
}

static void test_out_of_range_rejected() {
    // Review Focus 4: static tags, bad kinds, out-of-bounds indices, screen >= 255.
    IgdtRuntime rt;
    IgdtRuntimeInit(rt, g_igdtTablesVw);
    (void)IgdtConsumeDirty(rt);

    // Stock codes: branch index 0x1003 (0x00322860), state index 0x1005 (0x00322900).
    CHECK_EQ(IgdtSetBranch(rt, 0x010010f0u, 0), IGDT_ERR_BRANCH_RANGE);
    CHECK_EQ(IgdtSetState(rt, 0x03001b11u, 0), IGDT_ERR_STATE_RANGE);
    CHECK_EQ(IgdtSetBranch(rt, 0x03000001u, 0), IGDT_ERR_BAD_KIND);        // not a branch tag
    CHECK_EQ(IgdtSetColor(rt, 0x02000001u, 0xff00ff00u), IGDT_ERR_BAD_TAG);  // static (no bit 30)
    CHECK_EQ(IgdtSetColor(rt, 0x42006cfdu, 0xff00ff00u), IGDT_ERR_BAD_TAG);  // dyn_img OOB
    CHECK_EQ(IgdtSetAlpha(rt, 0x400030bau, 0x80), IGDT_ERR_BAD_TAG);         // dyn_grp OOB
    CHECK_EQ(IgdtSetPosY(rt, 0x45000e2au, 10), IGDT_ERR_BAD_TAG);            // dyn_txt OOB
    CHECK_EQ(IgdtSetScale(rt, 0x02000001u, 2.0f, 1.0f), IGDT_ERR_BAD_MATRIX_TAG);
    CHECK_EQ(IgdtSetTextAlign(rt, 0x45000e2au, 1, 0, 0), IGDT_ERR_RANGE);
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0xff), IGDT_ERR_SCREEN);
    CHECK(!IgdtConsumeDirty(rt));
}
static void test_init_values_and_reset() {
    IgdtRuntime rt;
    IgdtRuntimeInit(rt, g_igdtTablesVw);
    for (int i = 0; i < IGDT_LAYER_COUNT; ++i) CHECK_EQ(rt.layers[i], IGDT_SCREEN_NONE);

    // MediaOverview progress bar group 0x4010158f clips with clip_table[3741]
    // = (128, 348, 542, 15) from its group key (0x00323c48).
    IgdtClipRect area = {0, 0, 0, 0};
    CHECK_EQ(IgdtGetTouchArea(rt, 0x4010158fu, &area), IGDT_OK);
    CHECK_EQ(area.x, 128);
    CHECK_EQ(area.y, 348);
    CHECK_EQ(area.w, 542);
    CHECK_EQ(area.h, 15);

    // Dynamic text starts at its record: VInfoTxt (400, 113), untinted.
    int16_t x = 0, y = 0;
    CHECK_EQ(IgdtGetPosXY(rt, 0x45100058u, &x, &y), IGDT_OK);
    CHECK_EQ(x, 400);
    CHECK_EQ(y, 113);
    CHECK_EQ(rt.dyn_img[0x284].tint, 0xffffffffu);

    // Setting the same value is not a change.
    CHECK_EQ(IgdtSetPosXY(rt, 0x45100058u, 400, 113), IGDT_OK);
    CHECK(!IgdtConsumeDirty(rt));

    // Reset restores the record values.
    CHECK_EQ(IgdtSetPosXY(rt, 0x45100058u, 1, 2), IGDT_OK);
    CHECK_EQ(IgdtSetAlpha(rt, 0x45100058u, 0x40), IGDT_OK);
    CHECK_EQ(IgdtSetRotate(rt, 0x42100284u, 0.0f), IGDT_OK);
    CHECK(IgdtConsumeDirty(rt));
    CHECK_EQ(IgdtResetNode(rt, g_igdtTablesVw, 0x45100058u), IGDT_OK);
    CHECK(IgdtConsumeDirty(rt));
    CHECK_EQ(IgdtGetPosXY(rt, 0x45100058u, &x, &y), IGDT_OK);
    CHECK_EQ(x, 400);
    CHECK_EQ(y, 113);
    CHECK_EQ(rt.dyn_txt[0x58].alpha, 0xff);

    // Text align: three 2-bit fields of the RAM byte.
    CHECK_EQ(IgdtSetTextAlign(rt, 0x45100058u, 2, 1, 3), IGDT_OK);
    CHECK_EQ(rt.dyn_txt[0x58].align_override, 2 | 1 << 2 | 3 << 4);
    CHECK(rt.dyn_txt[0x58].has_align_override);

    // Text width delta (0x00322180): zeroed on init, rejects >= 0xe3f.
    CHECK_EQ(rt.text_width_delta[0xd7f], 0);
    IgdtConsumeDirty(rt);
    CHECK_EQ(IgdtSetTextWidthDelta(rt, 0xd7f, 0x47), IGDT_OK);
    CHECK_EQ(rt.text_width_delta[0xd7f], 0x47);
    CHECK(IgdtConsumeDirty(rt));
    CHECK_EQ(IgdtSetTextWidthDelta(rt, 0xd7f, 0x47), IGDT_OK);
    CHECK(!IgdtConsumeDirty(rt));
    CHECK_EQ(IgdtSetTextWidthDelta(rt, IGDT_TEXT_WIDTH_DELTA_COUNT, 1), IGDT_ERR_RANGE);
    CHECK(!IgdtConsumeDirty(rt));

    // Dynamic text foreground colour (0x0032333c).
    CHECK_EQ(IgdtSetFgColor(rt, 0x45100058u, 0xff1a1a1au), IGDT_OK);
    CHECK_EQ(rt.dyn_txt[0x58].fg_color, 0xff1a1a1au);
    CHECK(IgdtConsumeDirty(rt));
    CHECK_EQ(IgdtSetFgColor(rt, 0x45100058u, 0xff1a1a1au), IGDT_OK);
    CHECK(!IgdtConsumeDirty(rt));
    CHECK_EQ(IgdtSetFgColor(rt, 0x05100058u, 0xff1a1a1au), IGDT_ERR_BAD_TAG);

    // Hiding a screen that is not shown leaves its layer alone.
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0xfe), IGDT_OK);
    CHECK_EQ(IgdtLayerHideScreen(rt, g_igdtTablesVw, 0x04), IGDT_OK);
    CHECK_EQ(rt.layers[5], 0xfe);
}

void test_first_visible_layer_culling() {
    IgdtRuntime rt;
    IgdtRuntimeInit(rt, g_igdtTablesVw);
    // Base Radio (layer 0) alone -> start at layer 0.
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0xf9), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 0);

    // Seat-heater popup (0xa5, layer 18) with hidden full-screen backdrop (branch 0x41000080 -> 1)
    // must NOT cull Radio underneath.
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0xa5), IGDT_OK);
    CHECK_EQ(IgdtSetBranch(rt, 0x41000080u, 1), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 0);
    CHECK_EQ(IgdtLayerHideScreen(rt, g_igdtTablesVw, 0xa5), IGDT_OK);

    // Stacked opaque full-screen climate pages: 0x21 (layer 2), 0x23 (layer 3), 0x24 (layer 4).
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0x21), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 2);
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0x23), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 3);
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0x24), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 4);

    // Translucent popup (0x0c FsgOperate, layer 18) over 0x24 must NOT cull layer 4.
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0x0c), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 4);

    // Volume popup (0xde, layer 24) and VPopupCom (0x00, layer 18) must NOT cull layer 4.
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0xde), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 4);
    CHECK_EQ(IgdtLayerShowScreen(rt, g_igdtTablesVw, 0x00), IGDT_OK);
    CHECK_EQ(IgdtFirstVisibleLayer(g_igdtTablesVw, rt), 4);
}
#endif

static bool DummyDrawEidx0(uint16_t eidx, IgdtRuntimeImageDrawFn draw, void* draw_ctx, void* ctx) {
    if (eidx != 0 || !draw) return false;
    int* calls = static_cast<int*>(ctx);
    if (calls) ++(*calls);
    const uint8_t px[4] = {1, 2, 3, 4};
    IgdtRuntimeImage img = {1, 1, px};
    draw(img, draw_ctx);
    return true;
}

static bool DummyDrawEidx41(uint16_t eidx, IgdtRuntimeImageDrawFn draw, void* draw_ctx, void* ctx) {
    if (eidx != 0x41 || !draw) return false;
    int* calls = static_cast<int*>(ctx);
    if (calls) ++(*calls);
    const uint8_t px[4] = {5, 6, 7, 8};
    IgdtRuntimeImage img = {1, 1, px};
    draw(img, draw_ctx);
    return true;
}

static void DummyDrawSink(const IgdtRuntimeImage&, void* draw_ctx) {
    int* drawn = static_cast<int*>(draw_ctx);
    if (drawn) ++(*drawn);
}

static void test_runtime_image_callback_table() {
    IgdtRuntimeImageTable table;
    IgdtRuntimeImageTableInit(table);

    int calls0 = 0;
    int calls41 = 0;
    int drawn = 0;

    CHECK(!IgdtRuntimeImageRegister(table, 0, 0));
    CHECK(!IgdtRuntimeImageUnregister(table, 0, 0));
    CHECK(!IgdtRuntimeImageDispatch(table, 0, &DummyDrawSink, &drawn));

    // Coexistence of 0x27 (eidx 0) and 0x38 (eidx 0x41), plus idempotent re-register.
    CHECK(IgdtRuntimeImageRegister(table, &DummyDrawEidx0, &calls0));
    CHECK(IgdtRuntimeImageRegister(table, &DummyDrawEidx0, &calls0));
    CHECK(IgdtRuntimeImageRegister(table, &DummyDrawEidx41, &calls41));
    CHECK(IgdtRuntimeImageDispatch(table, 0, &DummyDrawSink, &drawn));
    CHECK(IgdtRuntimeImageDispatch(table, 0x41, &DummyDrawSink, &drawn));
    CHECK(!IgdtRuntimeImageDispatch(table, 0x7a, &DummyDrawSink, &drawn));
    CHECK_EQ(calls0, 1);
    CHECK_EQ(calls41, 1);
    CHECK_EQ(drawn, 2);

    // Null register must not wipe existing slots; wrong (cb, ctx) unregister is a no-op.
    CHECK(!IgdtRuntimeImageRegister(table, 0, 0));
    CHECK(!IgdtRuntimeImageUnregister(table, &DummyDrawEidx0, &calls41));
    CHECK(!IgdtRuntimeImageUnregister(table, &DummyDrawEidx41, &calls0));
    CHECK(IgdtRuntimeImageDispatch(table, 0, &DummyDrawSink, &drawn));
    CHECK(IgdtRuntimeImageDispatch(table, 0x41, &DummyDrawSink, &drawn));
    CHECK_EQ(calls0, 2);
    CHECK_EQ(calls41, 2);

    // Clearing one callback preserves the other.
    CHECK(IgdtRuntimeImageUnregister(table, &DummyDrawEidx0, &calls0));
    CHECK(!IgdtRuntimeImageUnregister(table, &DummyDrawEidx0, &calls0));
    CHECK(!IgdtRuntimeImageDispatch(table, 0, &DummyDrawSink, &drawn));
    CHECK(IgdtRuntimeImageDispatch(table, 0x41, &DummyDrawSink, &drawn));
    CHECK_EQ(calls41, 3);
    CHECK(IgdtRuntimeImageUnregister(table, &DummyDrawEidx41, &calls41));

    // Same cb with distinct ctx entries coexist and unregister independently; full table rejects.
    int ctxs[IGDT_MAX_RUNTIME_IMAGE_CALLBACKS + 1] = {};
    for (int i = 0; i < IGDT_MAX_RUNTIME_IMAGE_CALLBACKS; ++i) {
        CHECK(IgdtRuntimeImageRegister(table, &DummyDrawEidx0, &ctxs[i]));
    }
    CHECK(!IgdtRuntimeImageRegister(table, &DummyDrawEidx0, &ctxs[IGDT_MAX_RUNTIME_IMAGE_CALLBACKS]));
    CHECK(IgdtRuntimeImageUnregister(table, &DummyDrawEidx0, &ctxs[0]));
    CHECK(IgdtRuntimeImageRegister(table, &DummyDrawEidx0, &ctxs[IGDT_MAX_RUNTIME_IMAGE_CALLBACKS]));
}

int main() {
    RUN_TEST(test_runtime_image_callback_table);
#ifdef HMI_HAVE_IGDT_TABLES
    RUN_TEST(test_init_and_mutations);
    RUN_TEST(test_out_of_range_rejected);
    RUN_TEST(test_init_values_and_reset);
    RUN_TEST(test_first_visible_layer_culling);
#endif
    return test_summary();
}
