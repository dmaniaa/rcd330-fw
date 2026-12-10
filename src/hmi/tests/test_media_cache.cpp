#include "display/cache/vmediabrowsecache.h"
#include "display/page/media/media_format.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "tests/test_runner.h"

#include <stdio.h>
#include <string.h>

#include <vector>

namespace {

// Records the cache's requests and page callbacks.
class FakeCacheClient : public VMediaBrowseCacheClient {
public:
    FakeCacheClient() : requests(0), device(0), start(0), count(0), windows(0), first(0), caching(false) {}
    virtual void RequestBrowseUpdate(uint8_t d, uint16_t s, uint8_t c) {
        ++requests;
        device = d;
        start = s;
        count = c;
    }
    virtual void CacheWindowChanged(uint16_t f, bool c) {
        ++windows;
        first = f;
        caching = c;
    }
    int requests;
    uint8_t device;
    uint16_t start;
    uint8_t count;
    int windows;
    uint16_t first;
    bool caching;
};

// count wire records (0xa8 bytes) whose type is 3 and name "E<index>".
std::vector<uint8_t> Records(uint16_t first, uint16_t count) {
    std::vector<uint8_t> out(static_cast<size_t>(count) * 0xa8, 0);
    for (uint16_t i = 0; i < count; ++i) {
        uint8_t* r = &out[static_cast<size_t>(i) * 0xa8];
        const int32_t type = 3;
        memcpy(r, &type, 4);
        r[0x0c] = 4;
        char name[16];
        snprintf(name, sizeof(name), "E%u", static_cast<unsigned>(first + i));
        memcpy(r + 0x14, name, strlen(name));
    }
    return out;
}

} // namespace

// VMediaBrowseCache::Store (0x002c15dc): forward windows of up to 20 until
// the folder is cached, then the page is told caching stopped.
static void test_cache_forward_windows() {
    VMediaBrowseCache c;
    FakeCacheClient client;
    c.SetClient(&client);
    CHECK_EQ(c.GetDevice(), 0xff);
    CHECK_EQ(c.Init(2, 45, 0), 0);
    std::vector<uint8_t> w = Records(0, 20);
    CHECK_EQ(c.Store(0, 20, 1, &w[0]), 1);
    CHECK_EQ(c.GetCachedCount(), 20);
    CHECK_EQ(client.windows, 1);
    CHECK_EQ(client.first, 0);
    CHECK(client.caching);
    CHECK_EQ(client.requests, 1);
    CHECK_EQ(client.device, 2);
    CHECK_EQ(client.start, 21);   // 1-based
    CHECK_EQ(client.count, 20);
    // A window other than the one requested is refused.
    w = Records(10, 20);
    CHECK_EQ(c.Store(10, 20, 1, &w[0]), -1);
    w = Records(20, 20);
    CHECK_EQ(c.Store(20, 20, 1, &w[0]), 1);
    CHECK_EQ(client.start, 41);
    CHECK_EQ(client.count, 5);
    w = Records(40, 5);
    // STOCK-QUIRK: the result is the stale forward flag of the last request.
    CHECK_EQ(c.Store(40, 5, 1, &w[0]), 1);
    CHECK_EQ(client.requests, 2);
    CHECK_EQ(c.GetCachedCount(), 45);
    CHECK(!client.caching);
    const MediaBrowseCacheEntry* e = 0;
    CHECK_EQ(c.GetEntry(44, 1, &e), 0);
    CHECK(e != 0);
    CHECK_EQ(e->type, 3);
    CHECK_EQ(e->index, 44);
    CHECK_EQ(e->valid, 1);
    CHECK(strcmp(reinterpret_cast<const char*>(e->name), "E44") == 0);
    CHECK_EQ(c.GetEntry(44, 2, &e), -1);   // past the total
    CHECK_EQ(c.GetEntry(0, 1, 0), -1);
    // Mode 0 refreshes inside the cached range only.
    w = Records(100, 2);
    CHECK_EQ(c.Store(3, 2, 0, &w[0]), 1);
    CHECK_EQ(c.GetEntry(3, 1, &e), 0);
    CHECK(strcmp(reinterpret_cast<const char*>(e->name), "E100") == 0);
    CHECK_EQ(c.Store(44, 2, 0, &w[0]), -1);
    c.Clear();
    CHECK_EQ(c.GetDevice(), 0xff);
    CHECK_EQ(c.GetCachedCount(), 0);
    CHECK_EQ(c.GetEntry(0, 1, &e), -1);
}

// A first window that ends the folder fetches backwards to index 0; a
// stopped cache requests nothing.
static void test_cache_backward_and_stop() {
    VMediaBrowseCache c;
    FakeCacheClient client;
    c.SetClient(&client);
    c.Init(1, 50, 0);
    std::vector<uint8_t> w = Records(30, 20);
    CHECK_EQ(c.Store(30, 20, 1, &w[0]), 0);
    CHECK_EQ(client.first, 30);
    CHECK_EQ(client.start, 11);
    CHECK_EQ(client.count, 20);
    w = Records(10, 20);
    CHECK_EQ(c.Store(10, 20, 1, &w[0]), 0);
    CHECK_EQ(c.GetCachedCount(), 40);
    CHECK_EQ(client.first, 10);
    CHECK_EQ(client.start, 1);
    CHECK_EQ(client.count, 10);
    w = Records(0, 10);
    CHECK_EQ(c.Store(0, 10, 1, &w[0]), 0);
    CHECK_EQ(c.GetCachedCount(), 50);
    CHECK_EQ(client.requests, 2);

    VMediaBrowseCache s;
    FakeCacheClient quiet;
    s.SetClient(&quiet);
    s.Init(2, 30, 0);
    CHECK_EQ(s.StopFetch(), 0);
    w = Records(0, 20);
    CHECK_EQ(s.Store(0, 20, 1, &w[0]), 0);
    CHECK_EQ(quiet.requests, 0);
    CHECK_EQ(quiet.windows, 1);
    CHECK(quiet.caching);
    CHECK_EQ(s.SetEntryValue8(5, 7), 0);
    CHECK_EQ(s.SetEntryValue8(20, 7), -1);
}
static void test_media_format() {
    char b[16];
    CHECK(FormatMediaTime(65, false, b, sizeof(b)));
    CHECK_STREQ(b, "01:05");
    CHECK(FormatMediaTime(3661, false, b, sizeof(b)));
    CHECK_STREQ(b, "1:01:01");
    CHECK_EQ(ComputeMediaProgressWidth(5, 10, 100), 50);
    CHECK_EQ(ComputeMediaProgressWidth(11, 10, 100), 100);
    CHECK_EQ(ComputeMediaProgressWidth(1, 0, 100), 0);

    uint32_t out[8] = {};
    const uint8_t ascii[] = {'A', 'B'};
    CHECK_EQ(DecodeMediaTextBytes(ascii, sizeof(ascii), 0, out, 8), 2);
    CHECK_EQ(out[0], 'A');
    CHECK_EQ(out[1], 'B');

    const uint8_t utf8[] = {0xc3, 0xa9};
    CHECK_EQ(DecodeMediaTextBytes(utf8, sizeof(utf8), 1, out, 8), 1);
    CHECK_EQ(out[0], 0xe9);
    const uint8_t broken_utf8[] = {0xe2, 'A', 'B'};
    CHECK_EQ(DecodeMediaTextBytes(broken_utf8, sizeof(broken_utf8), 1, out, 8), 3);
    CHECK_EQ(out[0], 0xfffd);
    CHECK_EQ(out[1], 'A');
    CHECK_EQ(out[2], 'B');

    const uint8_t utf16le[] = {0xff, 0xfe, 0x3d, 0xd8, 0x00, 0xde};
    CHECK_EQ(DecodeMediaTextBytes(utf16le, sizeof(utf16le), 0, out, 8), 1);
    const uint32_t utf16le_codepoint = out[0];
    CHECK_EQ(DecodeMediaTextBytes(utf16le, sizeof(utf16le), 3, out, 8), 1);
    CHECK_EQ(out[0], utf16le_codepoint);
    CHECK_EQ(out[0], 0x1f600);

    const uint8_t utf16be[] = {0xfe, 0xff, 0xd8, 0x3d, 0xde, 0x00};
    CHECK_EQ(DecodeMediaTextBytes(utf16be, sizeof(utf16be), 0, out, 8), 1);
    CHECK_EQ(out[0], 0x1f600);

    const uint8_t truncated_utf16[] = {0xff, 0xfe, 0x3d, 0xd8};
    CHECK_EQ(DecodeMediaTextBytes(truncated_utf16, sizeof(truncated_utf16), 0, out, 8), 1);
    CHECK_EQ(out[0], 0xfffd);

    CHECK_EQ(DecodeMediaTextBytes(utf8, sizeof(utf8), 1, out, 0), 0);
}

static void test_decode_id3_tags() {
    uint8_t wire[16] = {0x0f, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xc3, 0xa9};
    MediaTagInfo tags;
    CHECK(DecodeMediaTagInfo(wire, sizeof(wire), &tags));
    CHECK_EQ(tags.title_len, 2);
    uint32_t title[4] = {};
    CHECK_EQ(DecodeMediaTextBytes(tags.title, tags.title_len, 1, title, 4), 1);
    CHECK_EQ(title[0], 0xe9);
    CHECK(!DecodeMediaTagInfo(wire, 15, &tags));
}

// VMediaMainOverview text / geometry helpers (stock 0x00070588, 0x0006e19c,
// 0x0006e104, 0x000683fc and the playtime case of 0x00072b88).
static void test_media_main_format() {
    char b[32];
    FormatMediaElapsedText(0, 0, 8, b, sizeof(b));
    CHECK_STREQ(b, "0:08 ");
    FormatMediaElapsedText(0, 12, 34, b, sizeof(b));
    CHECK_STREQ(b, "12:34 ");
    FormatMediaElapsedText(1, 2, 3, b, sizeof(b));
    CHECK_STREQ(b, "1:02:03 ");

    int rem_h = -1, rem_m = -1;
    FormatMediaRemainingText(15, 8, b, sizeof(b), &rem_h, &rem_m);
    CHECK_STREQ(b, "-0:07");
    CHECK_EQ(rem_h, 0);
    CHECK_EQ(rem_m, 0);
    FormatMediaRemainingText(3725, 0, b, sizeof(b), &rem_h, &rem_m);
    CHECK_STREQ(b, "-1:02:05");
    CHECK_EQ(rem_h, 1);
    CHECK_EQ(rem_m, 2);
    FormatMediaRemainingText(600, 0, b, sizeof(b), &rem_h, &rem_m);
    CHECK_STREQ(b, "-10:00");
    FormatMediaRemainingText(0, 5, b, sizeof(b), &rem_h, &rem_m);
    CHECK_STREQ(b, "--:--");
    FormatMediaRemainingText(10, 12, b, sizeof(b), &rem_h, &rem_m);
    CHECK_STREQ(b, "-0:00");

    // Ceiling of elapsed * 0x209 / total.
    CHECK_EQ(MediaProgressFill(8, 15), 278);
    CHECK_EQ(MediaProgressFill(15, 15), 0x209);
    CHECK_EQ(MediaProgressFill(1, 600), 1);
    CHECK_EQ(MediaProgressFill(0, 15), 0);
    CHECK_EQ(MediaProgressFill(3, 0), 0);

    // Touch x on the progress bar (origin 0x80, width 0x209) to seconds.
    CHECK_EQ(MediaSeekSeconds(0x80, 15), 0u);
    CHECK_EQ(MediaSeekSeconds(0x80 + 260, 15), 8u);
    CHECK_EQ(MediaSeekSeconds(0x289, 15), 15u);
    CHECK_EQ(MediaSeekSeconds(700, 15), 15u);

    // Remaining-time label x by the remaining hours / minutes.
    int16_t x = 0;
    CHECK(MediaRemainingLabelX(0, 7, &x));
    CHECK_EQ(x, -29);
    CHECK(MediaRemainingLabelX(0, 12, &x));
    CHECK_EQ(x, -17);
    CHECK(MediaRemainingLabelX(3, 0, &x));
    CHECK_EQ(x, 2);
    CHECK(MediaRemainingLabelX(12, 0, &x));
    CHECK_EQ(x, 15);

    // Play mode -> (mix index, repeat index); -1 leaves the button alone.
    int mix = 9, repeat = 9;
    CHECK(MediaPlayModeIndices(0, &mix, &repeat));
    CHECK_EQ(mix, 0); CHECK_EQ(repeat, 0);
    CHECK(MediaPlayModeIndices(3, &mix, &repeat));
    CHECK_EQ(mix, 1); CHECK_EQ(repeat, 0);
    CHECK(MediaPlayModeIndices(5, &mix, &repeat));
    CHECK_EQ(mix, -1); CHECK_EQ(repeat, 0);
    CHECK(MediaPlayModeIndices(7, &mix, &repeat));
    CHECK_EQ(mix, 0); CHECK_EQ(repeat, 1);
    CHECK(MediaPlayModeIndices(8, &mix, &repeat));
    CHECK_EQ(mix, 0); CHECK_EQ(repeat, 3);
    CHECK(MediaPlayModeIndices(9, &mix, &repeat));
    CHECK_EQ(mix, 0); CHECK_EQ(repeat, -1);
    CHECK(MediaPlayModeIndices(10, &mix, &repeat));
    CHECK_EQ(mix, 1); CHECK_EQ(repeat, 3);
    CHECK(MediaPlayModeIndices(11, &mix, &repeat));
    CHECK_EQ(mix, 1); CHECK_EQ(repeat, 1);
    CHECK(!MediaPlayModeIndices(1, &mix, &repeat));
    CHECK(!MediaPlayModeIndices(12, &mix, &repeat));
}

int main() {
    RUN_TEST(test_cache_forward_windows);
    RUN_TEST(test_cache_backward_and_stop);
    RUN_TEST(test_media_format);
    RUN_TEST(test_decode_id3_tags);
    RUN_TEST(test_media_main_format);
    return test_summary();
}
