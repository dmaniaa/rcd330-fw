// File name is ours; stock name unknown.
// VTunerData (the tuner status store VAMFMProxy fills while the tuner page is
// not up) and the frequency / preset / PS text of VTunerMainPage.
#include "display/page/tuner/tuner_format.h"
#include "display/page/tuner/vtunerdata.h"
#include "tests/test_runner.h"

// UTF-8 of the unit glyphs: U+F848 (FM "MHz") and U+F849 (AM "kHz") in the
// stock font, and the Russian (language 3) unit strings at 0x00414414 /
// 0x00414420.
#define MHZ "\xef\xa1\x88"
#define KHZ "\xef\xa1\x89"
#define MHZ_RU "\xd0\x9c\xd0\x93\xd1\x86"
#define KHZ_RU "\xd0\xba\xd0\x93\xd1\x86"

static void test_defaults() {
    VTunerData* d = VTunerData::Instance();
    CHECK(d == VTunerData::Instance());
    CHECK(!d->HasStationInfo());
    CHECK_EQ(d->StationListFm(), 1);  // 0x00198ef4 sets +0x64 = 1
    for (int i = 0; i < kAmfmStatusLen; ++i) CHECK_EQ(d->StationInfo()[i], 0);
    for (int i = 0; i < kAmfmPresetsLen; ++i) CHECK_EQ(d->Presets()[i], 0);
}

static void test_status_before_page() {
    VTunerData* d = VTunerData::Instance();
    const uint8_t st[kAmfmStatusLen] = {0x2e, 0x22, 'B', 'B', 'C', 0, 0, 0, 0, 0, 0, 1, 1, 0};
    uint8_t presets[kAmfmPresetsLen];
    for (int i = 0; i < kAmfmPresetsLen; ++i) presets[i] = (uint8_t)(i + 1);
    d->SetStationInfo(st);
    d->SetPresets(presets);
    CHECK(d->HasStationInfo());
    CHECK(memcmp(d->StationInfo(), st, sizeof(st)) == 0);
    CHECK(memcmp(d->Presets(), presets, sizeof(presets)) == 0);
    uint8_t st_out[kAmfmStatusLen];
    uint8_t presets_out[kAmfmPresetsLen];
    d->GetStationInfo(st_out);
    d->GetPresets(presets_out);
    CHECK(memcmp(st_out, st, sizeof(st)) == 0);
    CHECK(memcmp(presets_out, presets, sizeof(presets)) == 0);

    // 0x00199348: clears the PS bytes (+0xe..+0x15 = status [2..9]) only.
    d->ClearStationPs();
    CHECK_EQ(d->StationInfo()[0], 0x2e);
    for (int i = 2; i < 10; ++i) CHECK_EQ(d->StationInfo()[i], 0);
    CHECK_EQ(d->StationInfo()[11], 1);
    CHECK(d->HasStationInfo());

    d->SetStationListFm(0);
    CHECK_EQ(d->StationListFm(), 0);
    d->SetStationListFm(1);

    VTunerData::StoreStationInfo in;
    in.freq = "95.8 " MHZ;
    in.ps = "RCD 330";
    in.empty = 0;
    d->SetStoreStation(&in);
    d->SetStoreStation(0);  // NULL ignored
    VTunerData::StoreStationInfo out;
    d->GetStoreStation(&out);
    CHECK_STREQ(out.freq.c_str(), "95.8 " MHZ);
    CHECK_STREQ(out.ps.c_str(), "RCD 330");
    CHECK_EQ(out.empty, 0);
}

static void test_format_freq_edges() {
    char out[16];
    // FM (band 0..2): "%.1f " of freq / 100.0, then the unit glyph.
    FormatTunerFreq(0, 8700, out);  CHECK_STREQ(out, "87.0 " MHZ);
    FormatTunerFreq(0, 8750, out);  CHECK_STREQ(out, "87.5 " MHZ);
    FormatTunerFreq(2, 10800, out); CHECK_STREQ(out, "108.0 " MHZ);
    // 50 kHz step: printf rounds the double 87.55 (87.5499..) down.
    FormatTunerFreq(0, 8755, out);  CHECK_STREQ(out, "87.5 " MHZ);
    // AM (band 3..5): "%1 " of freq in kHz, then the unit glyph.
    FormatTunerFreq(3, 531, out);   CHECK_STREQ(out, "531 " KHZ);
    FormatTunerFreq(3, 540, out);   CHECK_STREQ(out, "540 " KHZ);  // one 9 kHz step
    FormatTunerFreq(5, 1602, out);  CHECK_STREQ(out, "1602 " KHZ);
    // Russian UI spells the unit out.
    FormatTunerFreqForLanguage(0, 10800, kTunerLangRussian, out); CHECK_STREQ(out, "108.0 " MHZ_RU);
    FormatTunerFreqForLanguage(3, 1602, kTunerLangRussian, out);  CHECK_STREQ(out, "1602 " KHZ_RU);
    FormatTunerFreqForLanguage(3, 531, 0, out);                   CHECK_STREQ(out, "531 " KHZ);
    // Widest values still fit.
    FormatTunerFreqForLanguage(0, 0xffff, kTunerLangRussian, out); CHECK_STREQ(out, "655.4 " MHZ_RU);
    FormatTunerFreqForLanguage(3, 0xffff, kTunerLangRussian, out); CHECK_STREQ(out, "65535 " KHZ_RU);
}

static void test_clamp_freq() {
    // UpdateStationInfo clamps band 0 to 10800 and band 3 to 1602 only.
    CHECK_EQ(ClampTunerFreq(0, 10900), 10800);
    CHECK_EQ(ClampTunerFreq(0, 10800), 10800);
    CHECK_EQ(ClampTunerFreq(1, 10900), 10900);
    CHECK_EQ(ClampTunerFreq(3, 1700), 1602);
    CHECK_EQ(ClampTunerFreq(3, 531), 531);
    CHECK_EQ(ClampTunerFreq(4, 1700), 1700);
    CHECK(TunerBandIsFm(2));
    CHECK(!TunerBandIsFm(3));
}

static void test_preset_text() {
    char out[16];
    CHECK(FormatTunerPresetText(0, 8750, 0, out)); CHECK_STREQ(out, "87.5 " MHZ);
    CHECK(FormatTunerPresetText(0, 10800, 0, out)); CHECK_STREQ(out, "108.0 " MHZ);
    CHECK(!FormatTunerPresetText(0, 0x3200, 0, out));  // VIP empty sentinel 12800
    CHECK_STREQ(out, "");
    // STOCK-QUIRK: a zero word is a frequency too.
    CHECK(FormatTunerPresetText(1, 0, 0, out)); CHECK_STREQ(out, "0.0 " MHZ);
    CHECK(FormatTunerPresetText(3, 1602, 0, out)); CHECK_STREQ(out, "1602 " KHZ);
    CHECK(FormatTunerPresetText(3, 20000, kTunerLangRussian, out)); CHECK_STREQ(out, "20000 " KHZ_RU);
    CHECK(!FormatTunerPresetText(3, 0xa0ab, 0, out));  // VIP empty sentinel 41131
}

static void test_preset_slots() {
    uint8_t presets[kAmfmPresetsLen];
    for (int w = 0; w < kAmfmPresetsLen / 2; ++w) {
        presets[2 * w] = (uint8_t)w;          // word w holds w
        presets[2 * w + 1] = 0x01;
    }
    // FM: words 1..5, 7..11, 13..17; AM: 19..23, 25..29, 31..35.
    CHECK_EQ(TunerPresetFreq(presets, 0, 0), 0x0101);
    CHECK_EQ(TunerPresetFreq(presets, 0, 4), 0x0105);
    CHECK_EQ(TunerPresetFreq(presets, 0, 5), 0x0107);
    CHECK_EQ(TunerPresetFreq(presets, 2, 14), 0x0111);
    CHECK_EQ(TunerPresetFreq(presets, 3, 0), 0x0113);
    CHECK_EQ(TunerPresetFreq(presets, 5, 14), 0x0123);
    CHECK_EQ(TunerPresetFreq(presets, 0, 15), 0);
    CHECK_EQ(TunerPresetFreq(presets, 0, -1), 0);
}

static void test_ps_text() {
    char out[9];
    const uint8_t full[8] = {'A', 'N', 'T', 'E', 'N', 'N', 'E', '1'};
    TunerPsText(full, out);
    CHECK_STREQ(out, "ANTENNE1");
    const uint8_t short_ps[8] = {'B', 'B', 'C', 0, 0, 0, 0, 0};
    TunerPsText(short_ps, out);
    CHECK_STREQ(out, "BBC");
}

// UpdatePresetsInfo (0x001232e4) matrix word of a preset slot, shared by
// the presets copy and the shown-words cache.
static void test_preset_words() {
    CHECK_EQ(TunerPresetWord(0, 0), 1);
    CHECK_EQ(TunerPresetWord(2, 4), 5);
    CHECK_EQ(TunerPresetWord(1, 5), 7);
    CHECK_EQ(TunerPresetWord(0, 14), 17);
    CHECK_EQ(TunerPresetWord(3, 0), 19);
    CHECK_EQ(TunerPresetWord(5, 14), 35);
    CHECK_EQ(TunerPresetWord(0, 15), -1);
    CHECK_EQ(TunerPresetWord(0, -1), -1);
}

// FreqToSliderPos (0x0011db6c): 0 stays 0, anything else is one past.
static void test_freq_to_slider_pos() {
    CHECK_EQ(FreqToSliderPos(8750, 10800, 8750, 370), 0);
    CHECK_EQ(FreqToSliderPos(8750, 10800, 10800, 370), 371);
    CHECK_EQ(FreqToSliderPos(8750, 10800, 9580, 370), 150);
    CHECK_EQ(FreqToSliderPos(531, 1602, 999, 370), 162);
    CHECK_EQ(FreqToSliderPos(8750, 8750, 8750, 370), 0);
}

int main() {
    RUN_TEST(test_defaults);
    RUN_TEST(test_status_before_page);
    RUN_TEST(test_format_freq_edges);
    RUN_TEST(test_clamp_freq);
    RUN_TEST(test_preset_text);
    RUN_TEST(test_preset_slots);
    RUN_TEST(test_ps_text);
    RUN_TEST(test_preset_words);
    RUN_TEST(test_freq_to_slider_pos);
    return test_summary();
}
