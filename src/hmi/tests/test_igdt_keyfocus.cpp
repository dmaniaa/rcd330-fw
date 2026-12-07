// File name is ours; stock name unknown.
// Host tests for display/igdt/igdt_keyfocus.cpp: the hard-key focus walk
// (stock 0x0031c1d0, the IGDT part of hmi_wrapper_igdt_post_button_event in
// the 0x000657dc export) and the release, 0x0031c5e0 with focus 0xff.
#include "display/igdt/igdt_keyfocus.h"

#include <string.h>

#include "tests/test_runner.h"

namespace {

IgdtKeyFocus g_focus;
int g_calls = 0;
IgdtKeyEvent g_last;
unsigned g_result = 0;
bool g_release_in_handler = false;

unsigned Handler(const IgdtKeyEvent* ev) {
    ++g_calls;
    g_last = *ev;
    if (g_release_in_handler) IgdtKeyFocusRelease(g_focus, (uint8_t)(ev->code >> 8));
    return g_result;
}

unsigned Other(const IgdtKeyEvent* ev) {
    (void)ev;
    ++g_calls;
    return 0;
}

struct Fixture {
    uint8_t layers[IGDT_KEY_LAYER_COUNT];
    IgdtScreenKeyHandler handlers[256];
    Fixture() {
        memset(layers, 0xff, sizeof(layers));
        memset(handlers, 0, sizeof(handlers));
        IgdtKeyFocusInit(g_focus);
        g_calls = 0;
        g_result = 0;
        g_release_in_handler = false;
    }
};

void TestNoHandlerReposts() {
    Fixture f;
    f.layers[0] = 0xf9;
    CHECK(!IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 1, 4));
    CHECK(g_focus.held_key == 1);   // the caller releases it after the re-post
}

void TestConsumedSetsFocusAndCode() {
    Fixture f;
    f.layers[0] = 0xf9;
    f.handlers[0xf9] = Handler;
    g_result = 1;
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 7, 3));
    CHECK(g_calls == 1);
    CHECK(g_last.screen == 0xf9);
    CHECK(g_last.code == (7 << 8 | 3));
    CHECK(g_focus.focus == 0xf9);
    // The next state of the held key goes straight to the focus screen.
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 7, 4));
    CHECK(g_calls == 2);
    CHECK(g_last.code == (7 << 8 | 4));
    // A release (state 0) forgets the key and the focus.
    IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 7, 0);
    CHECK(g_focus.held_key == 0xffff);
    CHECK(g_focus.focus == 0xff);
}

void TestWalksTopToBottom() {
    Fixture f;
    f.layers[0] = 0xf9;
    f.layers[5] = 0x10;
    f.handlers[0xf9] = Handler;
    f.handlers[0x10] = Other;
    g_result = 1;
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 1, 4));
    CHECK(g_calls == 2);            // 0x10 (top, returns 0), then 0xf9
    CHECK(g_focus.focus == 0xf9);
}

void TestNonzeroWithoutBit0SuppressesRepost() {
    Fixture f;
    f.layers[0] = 0xf9;
    f.handlers[0xf9] = Handler;
    g_result = 2;
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 1, 4));
    CHECK(g_focus.focus == 0xff);
}

void TestOtherHeldKeyDropped() {
    Fixture f;
    f.layers[0] = 0xf9;
    f.handlers[0xf9] = Handler;
    g_focus.held_key = 2;
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 1, 4));
    CHECK(g_calls == 0);
    CHECK(g_focus.held_key == 2);
}

void TestHandlerReleaseMakesNextDetentFresh() {
    Fixture f;
    f.layers[0] = 0xf9;
    f.handlers[0xf9] = Handler;
    g_result = 1;
    g_release_in_handler = true;   // like RREUpHandler's release_key(7)
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 7, 3));
    CHECK(g_focus.held_key == 0xffff);
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 7, 3));
    CHECK(g_calls == 2);
}

void TestFocusScreenGoneReposts() {
    Fixture f;
    f.layers[1] = 0x10;
    f.handlers[0x10] = Handler;
    g_result = 1;
    CHECK(IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 1, 3));
    f.layers[1] = 0xff;
    CHECK(!IgdtKeyFocusDispatch(g_focus, f.layers, f.handlers, 1, 4));
    CHECK(g_calls == 1);
}

void TestReleaseOnlyForHeldKey() {
    Fixture f;
    g_focus.held_key = 3;
    g_focus.focus = 0x10;
    IgdtKeyFocusRelease(g_focus, 4);
    CHECK(g_focus.held_key == 3);
    IgdtKeyFocusRelease(g_focus, 3);
    CHECK(g_focus.held_key == 0xffff);
    CHECK(g_focus.focus == 0xff);
}

} // namespace

int main() {
    TestNoHandlerReposts();
    TestConsumedSetsFocusAndCode();
    TestWalksTopToBottom();
    TestNonzeroWithoutBit0SuppressesRepost();
    TestOtherHeldKeyDropped();
    TestHandlerReleaseMakesNextDetentFresh();
    TestFocusScreenGoneReposts();
    TestReleaseOnlyForHeldKey();
    return TEST_RESULT();
}
