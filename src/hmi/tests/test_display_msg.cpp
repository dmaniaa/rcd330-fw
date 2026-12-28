// File name is ours; stock name unknown.
// DISPLAY_MSG packing (VDisplayTask::PostSubsystemMsg 0x00063bd8): the
// message VDisplayTask queues to SubsystemNotifyMsgSlot and VPageManager
// hands to every active page's OnReceiveMsg.
#include "display/display_msg.h"
#include "tests/test_runner.h"
#include "display/page/system_setup/setup_text.h"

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
    for (uint8_t lang = 0; lang < 5; ++lang) {
        DISPLAY_MSG msg;
        CHECK(PackDisplayMsgType(0xe, 1, lang, &lang, 0, &msg));
        CHECK_EQ(msg.type, 0xe);
        CHECK_EQ(msg.len, 2);
        CHECK_EQ(msg.grp, 1);
        CHECK_EQ(msg.sub, lang);
    }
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

static void test_setup_text() {
    CHECK_EQ(SetupFirstLine(-1, 2095), 0);
    CHECK_EQ(SetupFirstLine(2087, 2095), 2086);
    CHECK_EQ(SetupFirstLine(24, 32), 23);
    CHECK_EQ(SetupFirstLine(5, 32), 5);
    DISPLAY_MSG m = {};
    m.type = kDisplayMsgPower;
    m.grp = 12;
    m.sub = 10;
    char text[32];
    for (int i = 0; i < 69; ++i) m.data[i] = i;
    m.len = 70;
    CHECK(!SetupVersionText(m, 10, text, sizeof(text)));
    m.len = 71;
    CHECK(SetupVersionText(m, 10, text, sizeof(text)) && !strcmp(text, "0.1.2.3"));
    CHECK(SetupVersionText(m, 0, text, sizeof(text)) && !strcmp(text, "4.5.6.7"));
    CHECK(SetupVersionText(m, 4, text, sizeof(text)) && !strcmp(text, "8.9.10.11"));
    CHECK(SetupVersionText(m, 11, text, sizeof(text)) && !strcmp(text, "57.58.59_606162"));
    CHECK(SetupVersionText(m, 12, text, sizeof(text)) && !strcmp(text, "63.64.65_666768"));
    CHECK(!SetupVersionText(m, 3, text, sizeof(text)));
    m.type = 10;
    m.grp = 0x70;
    m.sub = 1;
    m.data[0] = 0x67;
    memcpy(m.data + 1, "1.2", 3);
    m.len = 6;
    CHECK(SetupVersionText(m, 3, text, sizeof(text)) && !strcmp(text, "1.2"));
    CHECK(!SetupVersionText(m, 2, text, sizeof(text)));
    m.data[0] = 0x68;
    CHECK(SetupVersionText(m, 2, text, sizeof(text)) && !strcmp(text, "1.2"));
    m.len = 3;
    CHECK(!SetupVersionText(m, 2, text, sizeof(text)));
}

static void test_car_display_message() {
    DISPLAY_MSG msg;
    uint8_t payload[] = {0x55,1,24,0,1};
    CHECK(PackDisplayMsgType(kDisplayMsgBap, 0x70, 1, payload, sizeof(payload), &msg));
    CHECK_EQ(msg.type, 10);
    CHECK_EQ(msg.len, 7);
    CHECK_EQ(msg.grp, 0x70);
    CHECK_EQ(msg.sub, 1);
    CHECK(!memcmp(msg.data, payload, sizeof(payload)));
    CHECK_EQ(msg.data[5], 0);
    CHECK(!PackDisplayMsgType(kDisplayMsgBap, 0x70, 1, 0, 0, &msg));
}

int main() {
    RUN_TEST(test_car_display_message);
    RUN_TEST(test_setup_text);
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
