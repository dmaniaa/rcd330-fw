// File name is ours; stock name unknown.
// The tuner page band-changing flag (impl +0x14f) across page replacement.
#include "display/page/tuner/tuner_band_flag.h"
#include "tests/test_runner.h"

// What VTunerMainPage's ctor / dtor do with the flag.
static void create_page() {
    TunerBandFlagPageCreated();
    TunerBandFlagReset();  // impl ctor 0x0012411c zeroes +0x14f
}

static void destroy_page() {
    TunerBandFlagPageDestroyed();
}

static void test_no_page_drops_vmf_write() {
    CHECK_EQ(TunerBandFlagLivePages(), 0);
    TunerBandFlagSetFromVmf(1);
    CHECK_EQ(TunerBandFlagGet(), 0);
}

static void test_recreate_resets_and_vmf_lands() {
    create_page();
    TunerBandFlagSet(1);
    CHECK_EQ(TunerBandFlagGet(), 1);
    destroy_page();
    create_page();
    CHECK_EQ(TunerBandFlagGet(), 0);
    TunerBandFlagSetFromVmf(1);
    CHECK_EQ(TunerBandFlagGet(), 1);
    destroy_page();
    TunerBandFlagReset();
}

// RemovePage deletes one removal late: the new page's ctor runs before the
// old page's dtor. The VMF write must still land afterwards.
static void test_deferred_delete_keeps_page_live() {
    create_page();          // old page
    TunerBandFlagSet(1);
    create_page();          // new page
    CHECK_EQ(TunerBandFlagGet(), 0);
    destroy_page();         // old page, late
    CHECK_EQ(TunerBandFlagLivePages(), 1);
    TunerBandFlagSetFromVmf(1);
    CHECK_EQ(TunerBandFlagGet(), 1);
    destroy_page();
    CHECK_EQ(TunerBandFlagLivePages(), 0);
}

int main() {
    RUN_TEST(test_no_page_drops_vmf_write);
    RUN_TEST(test_recreate_resets_and_vmf_lands);
    RUN_TEST(test_deferred_delete_keeps_page_live);
    return test_summary();
}
