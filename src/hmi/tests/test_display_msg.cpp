// File name is ours; stock name unknown.
// DISPLAY_MSG packing (VDisplayTask::PostSubsystemMsg 0x00063bd8): the
// message VDisplayTask queues to SubsystemNotifyMsgSlot and VPageManager
// hands to every active page's OnReceiveMsg.
#include "display/display_msg.h"
#include "tests/test_runner.h"

#include <stddef.h>

static uint8_t g_src[0x1200];

static void fill_src() {
    for (unsigned i = 0; i < sizeof(g_src); ++i) g_src[i] = (uint8_t)(i * 7 + 3);
}

static void test_layout() {
    // Stock memset / QMetaType copy size and field offsets (0x00063bd8).
    CHECK_EQ(sizeof(DISPLAY_MSG), 0x1008);
    CHECK_EQ(offsetof(DISPLAY_MSG, type), 0);
    CHECK_EQ(offsetof(DISPLAY_MSG, len), 4);
    CHECK_EQ(offsetof(DISPLAY_MSG, grp), 8);
    CHECK_EQ(offsetof(DISPLAY_MSG, sub), 9);
    CHECK_EQ(offsetof(DISPLAY_MSG, data), 10);
    CHECK_EQ(kDisplayMsgVmf, 7);
}

static void test_empty_payload() {
    DISPLAY_MSG m;
    memset(&m, 0xaa, sizeof(m));
    CHECK(PackDisplayMsg(0x6f, 0, g_src, 0, &m));
    CHECK_EQ(m.type, kDisplayMsgVmf);
    CHECK_EQ(m.len, 2);
    CHECK_EQ(m.grp, 0x6f);
    CHECK_EQ(m.sub, 0);
    // The whole message is zeroed first.
    CHECK_EQ(m.data[0], 0);
    CHECK_EQ(m.data[sizeof(m.data) - 1], 0);
}

static void test_small_payload() {
    DISPLAY_MSG m;
    memset(&m, 0xaa, sizeof(m));
    CHECK(PackDisplayMsg(0x6f, 0x01, g_src, 10, &m));
    CHECK_EQ(m.type, kDisplayMsgVmf);
    CHECK_EQ(m.len, 12);
    CHECK_EQ(m.grp, 0x6f);
    CHECK_EQ(m.sub, 0x01);
    CHECK(memcmp(m.data, g_src, 10) == 0);
    CHECK_EQ(m.data[10], 0);
}

static void test_len_limit() {
    DISPLAY_MSG m;
    CHECK(PackDisplayMsg(1, 2, g_src, 0xffd, &m));
    CHECK_EQ(m.len, 0xfff);
    CHECK(memcmp(m.data, g_src, 0xffd) == 0);
    CHECK_EQ(m.data[0xffd], 0);

    CHECK(PackDisplayMsg(1, 2, g_src, 0xffe, &m));
    CHECK_EQ(m.len, 0xfff);  // n + 2 = 0x1000, clamped
    CHECK(memcmp(m.data, g_src, 0xffe) == 0);
}

static void test_oversized_payload() {
    DISPLAY_MSG m;
    CHECK(PackDisplayMsg(1, 2, g_src, 0x1200, &m));
    CHECK_EQ(m.len, 0xfff);
    CHECK(memcmp(m.data, g_src, 0xffe) == 0);
}

// 0x00063e54: the media proxy's posts carry type 8.
static void test_media_type() {
    DISPLAY_MSG m;
    CHECK(PackDisplayMsgType(kDisplayMsgMedia, 0x2a, 2, g_src, 3, &m));
    CHECK_EQ(m.type, 8);
    CHECK_EQ(m.len, 5u);
    CHECK_EQ(m.grp, 0x2a);
    CHECK_EQ(m.sub, 2);
    CHECK_EQ(m.data[2], g_src[2]);
    CHECK(!PackDisplayMsgType(kDisplayMsgMedia, 0x2a, 2, NULL, 3, &m));
}

static void test_null_data() {
    DISPLAY_MSG m;
    memset(&m, 0x5a, sizeof(m));
    CHECK(!PackDisplayMsg(0x6f, 0, NULL, 10, &m));
    bool untouched = true;
    const uint8_t* p = (const uint8_t*)&m;
    for (unsigned i = 0; i < sizeof(m); ++i) {
        if (p[i] != 0x5a) untouched = false;
    }
    CHECK(untouched);
}

int main() {
    fill_src();
    RUN_TEST(test_layout);
    RUN_TEST(test_empty_payload);
    RUN_TEST(test_small_payload);
    RUN_TEST(test_len_limit);
    RUN_TEST(test_oversized_payload);
    RUN_TEST(test_media_type);
    RUN_TEST(test_null_data);
    return test_summary();
}
