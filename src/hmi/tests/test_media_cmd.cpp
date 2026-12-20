#include "control_logic/subsystem/media/media_cmd.h"
#include "tests/test_runner.h"
static void check(const MediaVmfMsg& m, const uint8_t* b, unsigned n) {
    CHECK_EQ(m.len, n);
    CHECK(memcmp(m.bytes,b,n)==0);
}
static void test_media_wire_rows() {
    CHECK_EQ(BuildMediaPlay(7,2,1).len, 8);
    const uint8_t play[]={0x29,0,0,4,3,7,2,1}; check(BuildMediaPlay(7,2,1),play,sizeof(play));
    const uint8_t pause[]={0x29,0,0,3,4,7,2}; check(BuildMediaPause(7,2),pause,sizeof(pause));
    const uint8_t ipod_pause[] = {0x29, 0, 0, 4, 4, 7, 1, 2};
    check(BuildMediaIpodPause(7, 1, 2), ipod_pause, sizeof(ipod_pause));
    const uint8_t ff[]={0x29,0,0,3,5,0,0}; check(BuildMediaFf(),ff,sizeof(ff));
    const uint8_t rw[]={0x29,0,0,3,6,0,0}; check(BuildMediaRw(),rw,sizeof(rw));
    const uint8_t next[]={0x29,0,0,3,8,7,0}; check(BuildMediaNext(7),next,sizeof(next));
    const uint8_t prev[]={0x29,0,0,3,7,7,0}; check(BuildMediaPrev(7),prev,sizeof(prev));
    const uint8_t shuffle[]={0x29,0,0,3,0x0c,1,7}; check(BuildMediaShuffle(1,7),shuffle,sizeof(shuffle));
    const uint8_t repeat[]={0x29,0,0,3,0x0d,2,7}; check(BuildMediaRepeat(2,7),repeat,sizeof(repeat));
    const uint8_t browseplay[]={0x29,0,0,3,0x0e,2,7}; check(BuildMediaBrowsePlay(2,7),browseplay,sizeof(browseplay));
    const uint8_t bshuffle[]={0x29,0,0,5,0x0f,1,2,3,4}; check(BuildMediaBrowseShuffle(1,2,3,4),bshuffle,sizeof(bshuffle));
    const uint8_t brepeat[]={0x29,0,0,5,0x10,1,2,3,4}; check(BuildMediaBrowseRepeat(1,2,3,4),brepeat,sizeof(brepeat));
    const uint8_t bstart[]={0x29,0,0,4,0x11,2,3,4}; check(BuildMediaBrowseStart(2,3,4),bstart,sizeof(bstart));
    const uint8_t browse[]={0x29,0,0,7,0x12,2,0x12,0x34,1,7,0}; check(BuildMediaBrowseIn(2,0x1234,1,7,0),browse,sizeof(browse));
    const uint8_t seek[]={0x29,0,0,7,0x1a,0,1,0,2,30,7}; check(BuildMediaDirectSeek(3750,7),seek,sizeof(seek));
    const uint8_t get[]={0x28,0,0,4,0x17,0x2a,1,0x12}; check(BuildMediaGetMsg(0x12),get,sizeof(get));
    const uint8_t update[]={0x29,0,0,5,0x13,2,0,9,20}; check(BuildMediaBrowseUpdate(2,9,20),update,sizeof(update));
    const uint8_t back[]={0x29,0,0,4,0x16,2,3,4}; check(BuildMediaBrowseBack(2,3,4),back,sizeof(back));
    const uint8_t unmount[]={0x29,0,0,3,0x19,2,0}; check(BuildMediaUnmount(2),unmount,sizeof(unmount));
    const uint8_t scope[]={0x29,0,0,2,0x20,1}; check(BuildMediaAutoModeScope(true),scope,sizeof(scope));
    for (uint8_t slot = 0; slot < 5; ++slot) {
        const uint8_t lang[] = {0x29, 0, 0, 2, 0x23, slot};
        check(BuildMediaNotifyLanguage(slot), lang, sizeof(lang));
    }
    const uint8_t reset[]={0x29,0,0,4,0x2a,0,0,0}; check(BuildMediaUsbReset(),reset,sizeof(reset));
    // 0x0015f6a8: {0x0200022a, 0x0316} as 6 bytes.
    const uint8_t ipod_end[]={0x2a,0x02,0x00,0x02,0x16,0x03}; check(BuildMediaIpodLoadingEnd(),ipod_end,sizeof(ipod_end));
    const uint8_t pmode[]={0x71,1,0,1,2}; check(BuildMediaPlayModeNotify(2),pmode,sizeof(pmode));
    const uint8_t app[]={0x71,0x0d,0,1,3}; check(BuildMediaAppConnNotify(3),app,sizeof(app));
    const uint8_t eject[]={0x29,0,0,3,0x0b,0,0}; check(BuildMediaLoadOrEject(),eject,sizeof(eject));
    const uint8_t force_eject[]={0x29,0,0,3,2,0,0}; check(BuildMediaForceEject(),force_eject,sizeof(force_eject));
    const uint8_t disc_eject[]={0x29,0,0,3,1,0,0}; check(BuildMediaEject(),disc_eject,sizeof(disc_eject));
    CHECK_EQ(BuildMediaBrowseUpdate(2,0,255).bytes[8],20);
}
int main(){ RUN_TEST(test_media_wire_rows); return test_summary(); }
