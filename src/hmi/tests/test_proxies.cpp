// File name is ours; stock name unknown.
#include "control_logic/subsystem/amfm/amfm_cmd.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/display/pop_page_table.h"
#include "control_logic/subsystem/media/media_proxy_state.h"
#include "display/page/media/media_popup_text.h"
#include "tests/test_runner.h"

static void test_audio_settings() {
    AudioSettings settings = {};
    const uint8_t scalar[] = {2, 3, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 17, 18, 19};
    for (unsigned i = 0; i < sizeof(scalar); ++i) {
        uint8_t reply[] = {scalar[i], 2};
        CHECK(!DecodeAudioSetting(reply, 1, &settings));
        CHECK(DecodeAudioSetting(reply, 2, &settings));
        CHECK_EQ(settings.value[scalar[i]], 2);
        reply[1] = 9;
        CHECK(DecodeAudioSetting(reply, 2, &settings));
        CHECK_EQ(settings.value[scalar[i]], scalar[i] >= 7 && scalar[i] <= 9 ? 0 : 9);
    }
    const uint8_t tone[] = {0x15, 1, 2, 3};
    const uint8_t all[] = {0x19, 8, 7};
    const uint8_t unknown[] = {0xff, 123};
    CHECK(!DecodeAudioSetting(0, 4, &settings));
    CHECK(!DecodeAudioSetting(unknown, 2, &settings));
    CHECK(!DecodeAudioSetting(tone, 3, &settings));
    CHECK(DecodeAudioSetting(tone, 4, &settings));
    CHECK_EQ(settings.value[0x15], 0x010203);
    CHECK(!DecodeAudioSetting(all, 2, &settings));
    CHECK(DecodeAudioSetting(all, 3, &settings));
    CHECK_EQ(settings.value[0x19], 8);
    CHECK_EQ(settings.value[0x1c], 7);
}

static void test_audio_requests() {
    // selector, payload length, reply group, data bytes
    const uint8_t requests[][5] = {
        {0,4,63,4,9}, {2,4,63,4,9}, {3,4,63,4,9}, {4,4,63,9,0},
        {6,4,63,4,9}, {7,3,63,9,0}, {8,3,63,9,0}, {9,3,63,9,0},
        {10,3,63,9,0}, {11,4,63,4,9}, {12,4,63,4,9}, {13,3,63,9,0},
        {14,4,63,4,9}, {15,4,63,4,9}, {16,4,63,4,9}, {17,3,63,9,0},
        {18,4,63,9,1}, {21,3,63,9,0}, {22,2,0,0,0}, {23,4,63,1,4},
        {25,2,63,0,0}, {28,4,63,4,9}
    };
    uint8_t msg[8];
    for (unsigned i = 0; i < sizeof(requests) / sizeof(requests[0]); ++i) {
        const uint8_t* v = requests[i];
        CHECK_EQ(BuildAudioRequest(v[0], 9, 4, msg), 4 + v[1]);
        const uint8_t expected[] = {0x3e, 0, 0, v[1], v[0], v[2], v[3], v[4]};
        for (int j = 0; j < 4 + v[1]; ++j) CHECK_EQ(msg[j], expected[j]);
    }
    CHECK(AudioClickEnabled(true, 1));
    CHECK(!AudioClickEnabled(true, 0));
    CHECK(!AudioClickEnabled(true, 2));
    CHECK(!AudioClickEnabled(false, 1));
    CHECK_EQ(BuildAudioRequest(0x15, 0, 4, msg), 7);
    CHECK_EQ(msg[6], 0);
    CHECK_EQ(BuildAudioRequest(0xff, 0, 0, msg), 0);
    CHECK_EQ(BuildAudioRequest(0, 0, 2, msg), 8);
    CHECK_EQ(msg[6], 2);
}

static void test_audio_volume_edges() {
    uint8_t resumed = 1;
    bool paused = false;
    CHECK_EQ(AudioVolumeTransition(5, 0, 0x50, 0, false, &resumed, &paused), kAudioPause);
    CHECK_EQ(AudioVolumeTransition(5, 0, 0x50, 0, false, &resumed, &paused), kAudioNoAction);
    CHECK_EQ(AudioVolumeTransition(5, 1, 0x50, 0, false, &resumed, &paused), kAudioResume);
    CHECK_EQ(AudioVolumeTransition(5, 2, 0x50, 0, false, &resumed, &paused), kAudioNoAction);
    CHECK_EQ(AudioVolumeTransition(6, 0, 0x60, 0, false, &resumed, &paused), kAudioReleaseIpod);
    CHECK_EQ(AudioVolumeTransition(6, 1, 0x60, 0, false, &resumed, &paused), kAudioNoAction);
    CHECK_EQ(AudioVolumeTransition(9, 0, 0x50, 0, false, &resumed, &paused), kAudioNoAction);
    CHECK_EQ(AudioVolumeTransition(8, 0, 0x50, 1, false, &resumed, &paused), kAudioPause);
    CHECK_EQ(AudioVolumeTransition(8, 1, 0x50, 1, false, &resumed, &paused), kAudioNoAction);
    CHECK_EQ(AudioVolumeTransition(8, 0, 0x50, 1, true, &resumed, &paused), kAudioPause);
    CHECK_EQ(AudioVolumeTransition(8, 1, 0x50, 1, true, &resumed, &paused), kAudioResume);
    CHECK_EQ(DecideAudioMuteMediaReaction(false, 0, 1, 1, 9, 10, 0x50, false, 8).set_play_mode, -1);
    CHECK_EQ(DecideAudioMuteMediaReaction(false, 0, 0, 1, 9, 10, 0x50, false, 8).set_play_mode, 0);
    CHECK_EQ(DecideAudioMuteMediaReaction(false, 1, 0, 0, 9, 10, 0x50, false, 8).set_play_mode, 1);
}

static void test_power_decoders() {
    PowerDevStatus dev = {0, 0};
    const uint8_t dev_bytes[5] = {0x05, 0x05, 0x00, 0x00, 0x00};  // CL_S=1, CL_15=1
    CHECK(DecodePowerDevStatus(dev_bytes, 5, &dev));
    CHECK_EQ(dev.acc_status, 1);
    CHECK_EQ(dev.ignition_status, 1);
    CHECK(!DecodePowerDevStatus(dev_bytes, 0, &dev));

    // 0x0005bab4: ignition = (b0 & 0x0c) >> 2, ACC = b0 & 0x03.
    const uint8_t ign_only[1] = {0x04};
    CHECK(DecodePowerDevStatus(ign_only, 1, &dev));
    CHECK_EQ(dev.acc_status, 0);
    CHECK_EQ(dev.ignition_status, 1);
    CHECK(!DecodePowerDevStatus(0, 5, &dev));
    CHECK(!DecodePowerDevStatus(dev_bytes, 5, 0));

    uint8_t mode = 0;
    const uint8_t mode_run[1] = {3};
    CHECK(DecodePowerModeChange(mode_run, 1, &mode));
    CHECK_EQ(mode, 3);
    CHECK(!DecodePowerModeChange(mode_run, 0, &mode));

    uint8_t audio_mode = 0;
    const uint8_t vip_radio[2] = {0x81, 0x10};
    CHECK(DecodeVipAudioMode(vip_radio, 2, &audio_mode));
    CHECK_EQ(audio_mode, 0x10);
    // Other 0x74:0x01 selectors (0x82 aux, 0x83 key, ...) are not audio mode.
    const uint8_t vip_aux[2] = {0x82, 0x01};
    CHECK(!DecodeVipAudioMode(vip_aux, 2, &audio_mode));
    CHECK(!DecodeVipAudioMode(vip_radio, 1, &audio_mode));
}

static void test_appconnect_pss_decoder() {
    AppConnectCoding ac = {1, 0, false, false, false, false};
    // pData[2] == 0 sets region_mode = pData[3], sub_mode = pData[5] (0x34ac5c).
    const uint8_t pkt0[6] = {0, 4, 0, 2, 0, 1};
    CHECK(DecodeAppConnectPss(pkt0, 6, &ac));
    CHECK_EQ(ac.region_mode, 2u);
    CHECK_EQ(ac.sub_mode, 1u);
    // pData[2] == 1 carries protocol availability flags (0x3474a8).
    const uint8_t pkt1[6] = {0, 5, 1, 1, 1, 1};
    CHECK(DecodeAppConnectPss(pkt1, 6, &ac));
    CHECK(ac.cp || ac.aa || ac.ml);
    CHECK(!DecodeAppConnectPss(pkt0, 3, &ac));

    // Full flag record: 0x3474a8 reads (pData + 3)[2,3,4,10] = cp, cl, ml, aa.
    AppConnectCoding full = {1, 0, false, false, false, false};
    const uint8_t pkt_full[14] = {0, 12, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1};
    CHECK(DecodeAppConnectPss(pkt_full, 14, &full));
    CHECK(!full.cp);
    CHECK(full.cl);
    CHECK(full.ml);
    CHECK(full.aa);
    CHECK_EQ(full.region_mode, 1u);  // flag record leaves the region alone

    // Unknown selector: rejected, state untouched.
    const uint8_t pkt_bad[6] = {0, 4, 7, 2, 0, 1};
    CHECK(!DecodeAppConnectPss(pkt_bad, 6, &full));
    CHECK_EQ(full.region_mode, 1u);
}

static void test_car_headline() {
    CarStatus car = {};
    uint8_t temp[] = {0x55,1,24,0,1};
    CHECK(DecodeCarStatus(temp, 5, &car));
    CHECK_EQ(CarHeadlineTemperature(car, true), -1000);
    car.fsg[0x16].status = 2;
    CHECK_EQ(CarHeadlineTemperature(car, true), 280);
    CHECK_EQ(CarHeadlineTemperature(car, false), -1000);
    temp[1] = 0xff;
    temp[2] = 0x9c;
    temp[3] = 1;
    CHECK(DecodeCarStatus(temp, 5, &car));
    CHECK_EQ(CarHeadlineTemperature(car, true), -100);
    CHECK_EQ(car.temperatureUnit, 1);
    temp[4] = 0;
    CHECK(DecodeCarStatus(temp, 5, &car));
    CHECK_EQ(CarHeadlineTemperature(car, true), -1000);
    uint8_t first[] = {0x3f,1}, second[] = {0x40,1,0,0,0}, enable[] = {0x61,1,0,0,0};
    CHECK(DecodeCarStatus(first, 2, &car));
    CHECK(!DecodeCarStatus(second, 4, &car));
    CHECK(DecodeCarStatus(second, 5, &car));
    CHECK_EQ(CarHeadlineBranch(car, true), 0);
    car.fsg[0x3c].status = 2;
    car.fsg[0x3a].status = 2;
    CHECK_EQ(CarHeadlineBranch(car, true), 1);
    CHECK(!DecodeCarStatus(enable, 4, &car));
    CHECK(DecodeCarStatus(enable, 5, &car));
    CHECK_EQ(CarHeadlineBranch(car, true), 3);
    CHECK_EQ(CarHeadlineBranch(car, false), 0);
    car.fsg[0x3c].status = 0xff;
    CHECK_EQ(CarHeadlineBranch(car, true), 2);
    second[0] = 0x2b;
    second[1] = 0;
    CHECK(DecodeCarStatus(second, 5, &car));
    CHECK_EQ(CarHeadlineBranch(car, true), 0);
}

static void test_car_adaptation() {
    CarAdaptation state = {};
    uint8_t record[62] = {0x70};
    uint8_t* data = record + 1;
    data[2] = 1;
    data[0x14] = 3;
    data[0x17] = 2;
    data[47] = 15;
    CHECK(!DecodeCarAdaptation(0xa1, 15, 0, 60, &state));
    CHECK(!DecodeCarAdaptation(0xa1, 15, data, 60, 0));
    CHECK(DecodeCarAdaptation(0xa1, 15, data, 60, &state));
    CHECK_EQ(state.flags[2], 1);
    CHECK_EQ(state.flags[47], 15);
    data[2] = 2;
    data[0x14] = 0;
    data[0x17] = 1;
    for (unsigned n = 0; n < 49; ++n) {
        CHECK(!DecodeCarAdaptation(0x70, 1, record, n, &state));
        if (n < 48 && n != 24) CHECK(!DecodeCarAdaptation(0xa1, 15, data, n, &state));
    }
    CHECK_EQ(state.flags[2], 1);
    CHECK_EQ(state.flags[0x14], 3);
    CHECK(DecodeCarAdaptation(0xa1, 15, data, 24, &state));
    CHECK_EQ(state.flags[2], 1);
    CHECK_EQ(state.flags[0x14] & 1, 0);
    CHECK_EQ(state.flags[0x17] & 1, 1);
    CHECK(DecodeCarAdaptation(0x70, 1, record, 49, &state));
    CHECK_EQ(state.flags[2], 2);
    data[2] = 0xf3;
    CHECK(DecodeCarAdaptation(0xa1, 15, data, 48, &state));
    CHECK_EQ(state.flags[2], 3);
    data[2] = 0;
    CHECK(DecodeCarAdaptation(0x70, 1, record, 62, &state));
    CHECK_EQ(state.flags[2], 0);
    record[0] = 0x71;
    CHECK(!DecodeCarAdaptation(0x70, 1, record, 61, &state));
    CHECK(!DecodeCarAdaptation(0xa1, 1, data, 60, &state));
}

static void test_car_status_lengths() {
    CarStatus state = {};
    uint8_t rows[][23] = {
        {0x0a,0x90,2,1}, {0x1b,2,0,0,120}, {0x1c,2,1,44},
        {0x1d,2,0,0,240}, {0x1e,2,2,88}, {0x53,2,128,0,7,1,0},
        {0x55,0xff,0x9c,1,1},
        {0x56,0,64,0,0,0,0,0,0,4,226,0,0,0,95,3,12,0,0,1,1,1},
        {0x57,0,1}, {0x58,0,2}
    };
    const unsigned lengths[] = {4,5,4,5,4,7,5,19,19,19};
    CHECK(!DecodeCarStatus(0, 23, &state));
    CHECK(!DecodeCarStatus(rows[0], 4, 0));
    for (unsigned i = 0; i < sizeof(rows)/sizeof(rows[0]); ++i) {
        CarStatus before = state;
        for (unsigned n = 0; n < lengths[i]; ++n) {
            CHECK(!DecodeCarStatus(rows[i], n, &state));
            CHECK(!memcmp(&state, &before, sizeof(state)));
        }
        CHECK(DecodeCarStatus(rows[i], lengths[i], &state));
        CHECK(DecodeCarStatus(rows[i], sizeof(rows[i]), &state));
    }
    CHECK_EQ(state.fsg[0x90].status, 2);
    CHECK_EQ(state.fsg[0x90].detail, 1);
    CHECK_EQ(state.service[0].value, 12000);
    CHECK_EQ(state.service[1].value, 300);
    CHECK_EQ(state.service[2].value, 24000);
    CHECK_EQ(state.service[3].value, 600);
    CHECK_EQ(state.range, 640);
    CHECK_EQ(state.temperature, -100);
    CHECK(state.temperatureValid);
    CHECK_EQ(state.trip[0].distance, 1250);
    CHECK_EQ(state.trip[0].minutes, 95);
    CHECK_EQ(state.trip[0].speed, 780);
    CHECK_EQ(state.trip[0].consumption, 64);
    CHECK_EQ(state.trip[1].consumption, 1);
    CHECK_EQ(state.trip[2].consumption, 2);
    uint8_t bad[] = {0x0a,0x91,2,1,0};
    CHECK(!DecodeCarStatus(bad, 5, &state));
    bad[0] = 0xff;
    CHECK(!DecodeCarStatus(bad, 5, &state));
    bad[0] = 0x55;
    CHECK(DecodeCarStatus(bad, 5, &state));
    CHECK(!state.temperatureValid);
    CHECK(DecodeCarStatus(rows[6], 5, &state));
    CHECK(state.temperatureValid);

    uint8_t fpa[] = {0x49, 3};
    CHECK(!DecodeCarStatus(fpa, 1, &state));
    CHECK(DecodeCarStatus(fpa, 2, &state));
    CHECK_EQ(state.drivingProfile, 3);
    uint8_t clim[] = {0x5b, 1};
    CHECK(!DecodeCarStatus(clim, 1, &state));
    CHECK(DecodeCarStatus(clim, 2, &state));
    CHECK_EQ(state.climatronicMode, 1);
    uint8_t fsg_trip[] = {0x0a, 0x19, 2, 0};
    CHECK(DecodeCarStatus(fsg_trip, 4, &state));
    CHECK(state.tripEnabled[0]);
    fsg_trip[2] = 0;
    CHECK(DecodeCarStatus(fsg_trip, 4, &state));
    CHECK(!state.tripEnabled[0]);
    CHECK(ScreenHasPhase2Page(0x0a));
    CHECK(ScreenHasPhase2Page(0x0e));
    CHECK(ScreenHasPhase2Page(0x16));
    CHECK(ScreenHasPhase2Page(0x17));
    CHECK(ScreenHasPhase2Page(0x19));

    uint8_t mfa45[10] = {0x45, 1, 0, 1, 1, 0, 1, 0, 1, 1};
    CHECK(!DecodeCarStatus(mfa45, 9, &state));
    CHECK(DecodeCarStatus(mfa45, 10, &state));
    CHECK_EQ(state.mfaFlags[0], 1);
    CHECK_EQ(state.mfaFlags[8], 1);
    uint8_t mfa46[3] = {0x46, 1, 0};
    CHECK(!DecodeCarStatus(mfa46, 2, &state));
    CHECK(DecodeCarStatus(mfa46, 3, &state));
    CHECK_EQ(state.mfaFlags[9], 1);
    CHECK_EQ(state.mfaFlags[10], 0);
    uint8_t mfa5e[10] = {0x5e, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    CHECK(DecodeCarStatus(mfa5e, 10, &state));
    CHECK(state.mfaCfg[0] && state.mfaCfg[8]);
    uint8_t ss9d[2] = {0x9d, 4};
    CHECK(DecodeCarStatus(ss9d, 2, &state));
    CHECK_EQ(state.ssState, 4);
    uint8_t ssa2[8] = {0xa2, 1, 0, 0, 0, 2, 0x10, 0x12};
    CHECK(!DecodeCarStatus(ssa2, 7, &state));
    CHECK(DecodeCarStatus(ssa2, 8, &state));
    CHECK_EQ(state.ssReasonCount, 2);
    CHECK_EQ(state.ssReasons[0], 0x10);
    CHECK_EQ(state.ssReasons[1], 0x12);
    uint8_t ssa3[7] = {0xa3, 1, 0, 0, 0, 1, 0x34};
    CHECK(!DecodeCarStatus(ssa3, 6, &state));
    CHECK(DecodeCarStatus(ssa3, 7, &state));
    CHECK_EQ(state.ssRestartCount, 1);
    CHECK_EQ(state.ssRestartReason, 0x34);

    // Task 6 coded vehicle settings decoders & phase2 screens.
    const uint8_t t6_screens[] = {0x09, 0x0b, 0x0d, 0x0f, 0x11, 0x12, 0x13, 0x14, 0x15, 0x18, 0x1b, 0x58, 0xb1, 0xb2, 0xb3};
    for (unsigned i = 0; i < sizeof(t6_screens); ++i) CHECK(ScreenHasPhase2Page(t6_screens[i]));

    uint8_t esc10[2] = {0x10, 2};
    CHECK(DecodeCarStatus(esc10, 2, &state));
    CHECK_EQ(state.escStatus, 2);
    uint8_t escb8[2] = {0xb8, 1};
    CHECK(DecodeCarStatus(escb8, 2, &state));
    CHECK_EQ(state.escTcType, 1);
    uint8_t esc25[6] = {0x25, 1, 1, 0, 1, 0};
    CHECK(DecodeCarStatus(esc25, 6, &state));
    CHECK(state.escValid[0] && !state.escValid[1] && state.escValid[2] && state.escValid[3]);

    uint8_t sight2c[4] = {0x2c, 1, 0, 1};
    CHECK(DecodeCarStatus(sight2c, 4, &state));
    CHECK_EQ(state.mirrorSync, 1);
    CHECK_EQ(state.mirrorLower, 0);
    CHECK_EQ(state.mirrorFold, 1);
    uint8_t sight2d[2] = {0x2d, 1};
    CHECK(DecodeCarStatus(sight2d, 2, &state));
    CHECK_EQ(state.autoWiper, 1);
    uint8_t sight2e[2] = {0x2e, 1};
    CHECK(DecodeCarStatus(sight2e, 2, &state));
    CHECK_EQ(state.rearWiper, 1);

    uint8_t seat9c[2] = {0x9c, 1};
    CHECK(DecodeCarStatus(seat9c, 2, &state));
    CHECK_EQ(state.seatKeyActive, 1);
    uint8_t seat89[3] = {0x89, 1, 0};
    CHECK(DecodeCarStatus(seat89, 3, &state));
    CHECK_EQ(state.seatEasyLeft, 1);
    CHECK_EQ(state.seatEasyRight, 0);

    uint8_t oc78[2] = {0x78, 2};
    CHECK(DecodeCarStatus(oc78, 2, &state));
    CHECK_EQ(state.winComfort, 2);
    uint8_t oc20[3] = {0x20, 1, 2};
    CHECK(DecodeCarStatus(oc20, 3, &state));
    CHECK_EQ(state.doorUnlockZone, 1);
    CHECK_EQ(state.doorUnlockMode, 2);

    uint8_t light11[2] = {0x11, 75};
    CHECK(DecodeCarStatus(light11, 2, &state));
    CHECK_EQ(state.lightPanel, 75);
    uint8_t light91[2] = {0x91, 2};
    CHECK(DecodeCarStatus(light91, 2, &state));
    CHECK_EQ(state.lightSwitchTime, 2);
    uint8_t light95[2] = {0x95, 1};
    CHECK(DecodeCarStatus(light95, 2, &state));
    CHECK_EQ(state.lightTravelMode, 1);

    uint8_t da7b[2] = {0x7b, 3};
    CHECK(DecodeCarStatus(da7b, 2, &state));
    CHECK_EQ(state.daAccDist, 3);
    uint8_t da83[2] = {0x83, 4};
    CHECK(DecodeCarStatus(da83, 2, &state));
    CHECK_EQ(state.daSideBright, 4);

    // Personalization 0x99 op=1 data record: count=1, slot 0 = "Driver 1" (type=1)
    uint8_t pers99[16] = {0x99, 1, 0, 0, 0, 1, 1, 8, 'D','r','i','v','e','r',' ','1'};
    CHECK(DecodeCarStatus(pers99, 16, &state));
    CHECK_EQ(state.persUsers[0].type, 1);
    CHECK_EQ(state.persUsers[0].len, 8);
    CHECK_EQ(state.persUsers[0].name[0], 'D');
}

static void test_bap_and_audio_decoders() {
    BapExtTemp env = {0, 0, true, false};
    // 20.5 C => (20.5 + 50) * 2 = 141; unit=0 (C), valid=0, night=1.
    const uint8_t a2_05[7] = {100, 141, 0, 0, 0, 1, 0};
    CHECK(DecodeBapEnvStatus(a2_05, 7, &env));
    CHECK_EQ(env.temp_half_c, 41);
    CHECK_EQ(env.unit_f, 0);
    CHECK(!env.invalid);
    CHECK(env.night_mode);
    // 0x000b9970: pData[3] == 1 or a zero raw temperature marks it invalid.
    const uint8_t a2_05_bad[7] = {100, 141, 0, 1, 0, 0, 0};
    CHECK(DecodeBapEnvStatus(a2_05_bad, 7, &env));
    CHECK(env.invalid);
    CHECK(!env.night_mode);
    CHECK(!DecodeBapEnvStatus(a2_05, 6, &env));

    AudioVolumeStatus av = {0, 0, 0, 0, 0, false};
    const uint8_t vol[6] = {0x00, 12, 12, 10, 8, 9};
    CHECK(DecodeAudioVolumeOrMute(vol, 6, &av));
    CHECK_EQ(av.active, 12);
    const uint8_t mute[5] = {0x04, 1, 1, 0, 0};
    CHECK(DecodeAudioVolumeOrMute(mute, 5, &av));
    CHECK(av.muted);
    CHECK_EQ(av.active, 12);  // mute status keeps the last volume
    const uint8_t other[2] = {0x02, 30};
    CHECK(!DecodeAudioVolumeOrMute(other, 2, &av));
    CHECK(!DecodeAudioVolumeOrMute(vol, 3, &av));
}

// VAudioProxy::RecieveVmfMsg 0x00049f24, AUDIO_AM_HMI_MUTE_STATUS: the
// media play-mode side of a mute status (pData[1] HMI mute, pData[2] mute).
static void test_audio_mute_media_reaction() {
    // Pause tap: SetMuteCmd answers "1 1": play mode 0, then a second pause
    // (USB, volume 10, pause-mute flag clear).
    AudioMuteMediaReaction r = DecideAudioMuteMediaReaction(false, 0, 1, 1, 5, 10, 0, false);
    CHECK_EQ(r.set_play_mode, 0);
    CHECK(r.pause);
    // Unmute "0 0" after being muted: play mode 1, no pause.
    r = DecideAudioMuteMediaReaction(true, 1, 0, 0, 5, 10, 0, false);
    CHECK_EQ(r.set_play_mode, 1);
    CHECK(!r.pause);
    // Repeated "1 1": no change, no second pause.
    r = DecideAudioMuteMediaReaction(true, 1, 1, 1, 5, 10, 0, false);
    CHECK_EQ(r.set_play_mode, -1);
    CHECK(!r.pause);
    // Volume 0, the pause-mute flag set, or a non-media source: no pause.
    CHECK(!DecideAudioMuteMediaReaction(false, 0, 1, 1, 5, 0, 0, false).pause);
    CHECK(!DecideAudioMuteMediaReaction(false, 0, 1, 1, 7, 10, 0, true).pause);
    CHECK(!DecideAudioMuteMediaReaction(false, 0, 1, 1, 1, 10, 0, false).pause);
    CHECK(DecideAudioMuteMediaReaction(false, 0, 1, 1, 8, 10, 0, false).pause);
    // iPod pauses only in play status 0x50.
    CHECK(!DecideAudioMuteMediaReaction(false, 0, 1, 1, 6, 10, 0x60, false).pause);
    CHECK(DecideAudioMuteMediaReaction(false, 0, 1, 1, 6, 10, 0x50, false).pause);
}

static void test_display_page_tables() {
    // 0x003f3ac4: audio source 3..16 -> logical main page, else Tuner (1).
    CHECK_EQ(MainPageForAudioSource(0), 1);
    CHECK_EQ(MainPageForAudioSource(2), 1);
    CHECK_EQ(MainPageForAudioSource(3), 2);
    CHECK_EQ(MainPageForAudioSource(9), 4);
    CHECK_EQ(MainPageForAudioSource(13), 10);
    CHECK_EQ(MainPageForAudioSource(14), 1);
    CHECK_EQ(MainPageForAudioSource(16), 2);
    CHECK_EQ(MainPageForAudioSource(17), 1);
    CHECK_EQ(MainPageForAudioSource(-5), 1);

    // 0x003f3850: logical page -> IGDT screen id.
    CHECK_EQ(ScreenForPage(1), 0xf9);   // Tuner
    CHECK_EQ(ScreenForPage(2), 0x52);   // Media overview
    CHECK_EQ(ScreenForPage(3), 0x0a);   // Car
    CHECK(PageHasPhase2Screen(3));
    CHECK_EQ(ScreenForPage(9), 0x04);   // App-Connect idle
    CHECK_EQ(ScreenForPage(0x14), 0x59);
    CHECK_EQ(ScreenForPage(0x15), 0x00);  // past the table
    CHECK_EQ(ScreenForPage(-1), 0x00);
    // InsertPage must not force-show screen 0 for phase-3 / unmapped pages.
    // Only pages whose screen VPageManager builds in phase 2 count.
    CHECK(PageHasPhase2Screen(1));      // 0xf9 Tuner
    CHECK(PageHasPhase2Screen(9));      // 0x04 App-Connect idle
    CHECK(PageHasPhase2Screen(2));      // 0x52 Media overview
    CHECK(!PageHasPhase2Screen(8));     // 0x02 App-Connect menu: phase 3
    CHECK(PageHasPhase2Screen(0x14));   // 0x59: vdiag_mqb_displaytest (Phase 3h Task 3)
    CHECK(!PageHasPhase2Screen(10));    // MirrorLink, MainPageForAudioSource(13)
    CHECK(!PageHasPhase2Screen(MainPageForAudioSource(13)));
    CHECK(!PageHasPhase2Screen(0));
    CHECK(!PageHasPhase2Screen(0x15));
    CHECK(!PageHasPhase2Screen(-1));
}

static void test_media_main_page_is_phase2_supported() {
    // The screens VPageManager::ShowPage builds in phase 2.
    CHECK(ScreenHasPhase2Page(0xf9));
    CHECK(ScreenHasPhase2Page(0x04));
    CHECK(ScreenHasPhase2Page(0x03));
    CHECK(ScreenHasPhase2Page(0xfa));
    CHECK(ScreenHasPhase2Page(0xfb));
    CHECK(ScreenHasPhase2Page(0xfc));
    CHECK(ScreenHasPhase2Page(0xfd));
    CHECK(ScreenHasPhase2Page(0xf8));
    CHECK(ScreenHasPhase2Page(0xdd));
    CHECK(ScreenHasPhase2Page(0x52));
    CHECK(ScreenHasPhase2Page(0x4f));
    CHECK(ScreenHasPhase2Page(0x53));
    CHECK(ScreenHasPhase2Page(0x50));
    CHECK(ScreenHasPhase2Page(0x51));
    CHECK(ScreenHasPhase2Page(0xb5));
    CHECK(ScreenHasPhase2Page(0xde));
    CHECK(ScreenHasPhase2Page(0xe6));
    CHECK(ScreenHasPhase2Page(0xf6));
    CHECK(ScreenHasPhase2Page(0xf7));
    CHECK(ScreenHasPhase2Page(0xfe));
    CHECK(ScreenHasPhase2Page(0xca));
    CHECK(!ScreenHasPhase2Page(0x02));
    // Screen 0x00 is VPopupCom (Task 9); page 0 still has no screen.
    CHECK(ScreenHasPhase2Page(0x00));
    CHECK(ScreenHasPhase2Page(0x77));
    CHECK(ScreenHasPhase2Page(0x7f));
    CHECK(ScreenHasPhase2Page(0xc9));
    // Task 7 climate screens
    const uint8_t clim_screens[] = {0x08, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0xa5};
    for (unsigned i = 0; i < sizeof(clim_screens); ++i) CHECK(ScreenHasPhase2Page(clim_screens[i]));
    // Task 8 OPS / PDC screens
    CHECK(ScreenHasPhase2Page(0x10));
    CHECK(ScreenHasPhase2Page(0x1a));

    // Boot with media as the last source: screen 0x52 is built directly.
    const int boot_page = MainPageForAudioSource(3);
    CHECK_EQ(boot_page, 2);
    int show = -1;
    CHECK_EQ(ResolvePhase2Page(boot_page, 0, &show), kPhase2PageShow);
    CHECK_EQ(show, 2);
    CHECK_EQ(ScreenForPage(show), 0x52);
    CHECK(PageHasPhase2Screen(show));
    // App-Connect menu (8) at boot: same fallback.
    show = -1;
    CHECK_EQ(ResolvePhase2Page(8, 0, &show), kPhase2PageFallBack);
    CHECK_EQ(show, 1);

    // With a main page up (tuner shown, g_lastMainPage 1) the request is
    // dropped: no page change, no state change.
    show = -1;
    CHECK_EQ(ResolvePhase2Page(2, 1, &show), kPhase2PageShow);
    CHECK_EQ(show, 2);
    // Phase-2 pages show as asked.
    CHECK_EQ(ResolvePhase2Page(1, 0, &show), kPhase2PageShow);
    CHECK_EQ(show, 1);
    CHECK_EQ(ResolvePhase2Page(9, 1, &show), kPhase2PageShow);
    CHECK_EQ(show, 9);
    // MirrorLink (10) keeps its own branch: dropped even at boot.
    show = -1;
    CHECK_EQ(ResolvePhase2Page(10, 0, &show), kPhase2PageIgnore);
    CHECK_EQ(show, -1);
    // Phase-3f PDC setup page (0x0c -> screen 0x10) is implemented.
    CHECK_EQ(ResolvePhase2Page(0x0c, 0, &show), kPhase2PageShow);
    CHECK_EQ(show, 0x0c);
    // Non-main pages without an implemented screen never fall back.
    show = -1;
    CHECK_EQ(ResolvePhase2Page(0, 0, &show), kPhase2PageIgnore);
    CHECK_EQ(ResolvePhase2Page(0x15, 0, &show), kPhase2PageIgnore);
    CHECK_EQ(show, -1);
    CHECK_EQ(ResolvePhase2Page(2, 0, 0), kPhase2PageIgnore);
}

static void test_power_run_boot_order() {
    // main(): SetStartupDone(1) before VmfThread::start() (DEVIATION).
    PowerRunFlags f = {1, 0, 0};
    // 1. An early PA_OUT_MODE_CHG RUN, before any 0x81 audio mode: dropped.
    CHECK_EQ(EvaluatePowerRunMode(&f, 0), kPowerRunIgnored);
    CHECK_EQ(f.hmi_run, 0);
    // 2. 0x81 audio mode: tuner channel set, SetStartupDone(2), and
    //    GetPwrCurStateToPowerAgent asks for the power mode again.
    f.startup_state = 2;
    // 3. The RUN reply shows the main page.
    CHECK_EQ(EvaluatePowerRunMode(&f, 1), kPowerRunShowMainPage);
    CHECK_EQ(f.hmi_run, 1);
    // A further RUN is a repeat until OnSaveAudioModeToVIP sets running_init 2.
    CHECK_EQ(EvaluatePowerRunMode(&f, 1), kPowerRunIgnored);
    f.running_init = 2;
    CHECK_EQ(EvaluatePowerRunMode(&f, 1), kPowerRunShowMainPage);
    CHECK_EQ(f.running_init, 1);

    // Stock order (startup state still 0 when the early RUN arrives): the
    // RUN sets hmi_run without a page and the reply is dropped as a repeat.
    // This is the boot stall the main() ordering avoids.
    PowerRunFlags stock = {0, 0, 0};
    CHECK_EQ(EvaluatePowerRunMode(&stock, 0), kPowerRunNoAudioYet);
    CHECK_EQ(stock.hmi_run, 1);
    stock.startup_state = 2;
    CHECK_EQ(EvaluatePowerRunMode(&stock, 1), kPowerRunIgnored);

    // WS_IDLE (startup state 1) drops RUN; NULL flags are refused.
    PowerRunFlags idle = {1, 0, 0};
    CHECK_EQ(EvaluatePowerRunMode(&idle, 1), kPowerRunIgnored);
    CHECK_EQ(EvaluatePowerRunMode(0, 1), kPowerRunIgnored);
}

static void test_power_wake_state_cycle_recovers_run() {
    // pwr_agent's WS_IDLE -> WS_RUNNING cycle can arrive after the boot page
    // is up (our hmi starts faster than stock). Both states clear hmi_run, so
    // without a new RUN every key is dropped (VControlTask 0x000322bc).
    PowerRunFlags f = {2, 1, 1};  // boot page shown
    CHECK(!ApplyPowerWakeState(&f, kWakeStateIdle));
    CHECK_EQ(f.startup_state, 1);
    CHECK_EQ(f.hmi_run, 0);
    CHECK_EQ(f.running_init, 0);
    // WS_RUNNING asks the VIP for its audio mode (0x0004776c) ...
    CHECK(ApplyPowerWakeState(&f, kWakeStateRunning));
    CHECK_EQ(f.hmi_run, 0);
    CHECK_EQ(f.running_init, 1);
    // ... whose 0x81 answer sets startup state 2 and re-requests the power
    // state; the RUN reply then shows the main page and sets hmi_run again.
    f.startup_state = 2;
    CHECK_EQ(EvaluatePowerRunMode(&f, 1), kPowerRunShowMainPage);
    CHECK_EQ(f.hmi_run, 1);
    // Unknown wake states only clear hmi_run (as stock); NULL flags are refused.
    PowerRunFlags g = {2, 1, 1};
    CHECK(!ApplyPowerWakeState(&g, 3));
    CHECK_EQ(g.startup_state, 2);
    CHECK_EQ(g.running_init, 1);
    CHECK_EQ(g.hmi_run, 0);
    CHECK(!ApplyPowerWakeState(0, kWakeStateRunning));
    // OnGetAudioModeFromVIP: group 0x8f, sub 0x27, length 1, payload 2.
    const uint8_t expect[5] = {0x8f, 0x27, 0x00, 0x01, 0x02};
    for (int i = 0; i < 5; ++i) CHECK_EQ(kGetAudioModeFromVipMsg[i], expect[i]);
}

static void test_touch_tone_setup_block() {
    uint8_t reply[kSetupReplyBytes] = {0x4b, 0, 0xa5, 0, 0, 0, 20};
    for (unsigned i = 7; i < sizeof(reply); ++i) reply[i] = 0x80 + i;
    uint8_t write[kSetupWriteBytes] = {};
    CHECK(IsCompleteSetupReply(reply, sizeof(reply)));
    for (int enabled = 0; enabled <= 1; ++enabled) {
        CHECK(BuildPssWriteTouchTone(reply, sizeof(reply), enabled != 0, write));
        const uint8_t header[] = {0x8c, 1, 0, 27, 0x72, 0x4b, 0xa5, 0, 0, 0, 20};
        for (unsigned i = 0; i < sizeof(header); ++i) CHECK_EQ(write[i], header[i]);
        for (int i = 0; i < 20; ++i) CHECK_EQ(write[11 + i], i == 2 ? enabled : reply[7 + i]);
        CHECK_EQ(reply[9], 0x89);
    }
    CHECK(!BuildPssWriteTouchTone(0, 27, true, write));
    for (int len = 0; len < 27; ++len) CHECK(!BuildPssWriteTouchTone(reply, len, true, write));
    CHECK(!BuildPssWriteTouchTone(reply, 28, true, write));
    for (int i = 0; i <= 6; ++i) {
        if (i == 2) continue;  // any client tag is valid
        reply[i] ^= 1;
        CHECK(!BuildPssWriteTouchTone(reply, sizeof(reply), false, write));
        reply[i] ^= 1;
    }
    reply[1] = kPssStatusNotReady;
    CHECK(!BuildPssWriteTouchTone(reply, sizeof(reply), false, write));
    CHECK_EQ(write[13], 1);  // rejected replies never produce a partial write
}

static void test_setup_edits_and_exlap() {
    uint8_t reply[27] = {0x4b, 0, 0x55, 0, 0, 0, 20, 0xaa, 2, 1, 1, 1};
    reply[26] = 0xfe;
    uint8_t write[31] = {};
    CHECK_EQ(kPssReadReplySub, 0xc9);
    uint8_t ack[] = {0x4b, 1};
    CHECK(FailedSetupWrite(0xca, ack, 2));
    CHECK(!FailedSetupWrite(0xc9, ack, 2));
    CHECK(!FailedSetupWrite(0xca, ack, 1));
    ack[1] = 0;
    CHECK(!FailedSetupWrite(0xca, ack, 2));
    ack[1] = 2;
    CHECK(!FailedSetupWrite(0xca, ack, 2));
    ack[1] = 9;
    CHECK(FailedSetupWrite(0xca, ack, 2));
    CHECK(BuildPssSetupWrite(reply, 27, kSetupRegion, 4, write));
    CHECK_EQ(write[4 + 0x0b], 4);
    reply[kSetupRegion] = write[4 + 0x0b];
    CHECK(BuildPssSetupWrite(reply, 27, kSetupTouchTone, 0, write));
    CHECK_EQ(write[13], 0);
    CHECK_EQ(write[15], 4);
    CHECK_EQ(write[30], 0xfe);
    CHECK(BuildPssSetupWrite(reply, 27, kSetupActive, 1, write));
    CHECK_EQ(write[4 + 0x16], 1);
    CHECK(!BuildPssSetupWrite(reply, 27, kSetupActive, 2, write));
    CHECK(!BuildPssSetupWrite(reply, 27, kSetupClock, 2, write));
    CHECK(!BuildPssSetupWrite(reply, 27, kSetupBrightness, 5, write));
    CHECK(!BuildPssSetupWrite(reply, 27, kSetupRegion, 5, write));
    CHECK(BuildPssSetupWrite(reply, 27, kSetupRegion, 0xff, write));
    CHECK(BuildPssSetupWrite(reply, 27, kSetupBrightness, 4, write));
    CHECK_EQ(write[12], 4);
    uint8_t exlap[] = {0x60, 0, 0, 0, 0, 0, 1, 1};
    bool enabled = false;
    for (int n = 0; n < 8; ++n) CHECK(!DecodeExlapReply(exlap, n, &enabled));
    CHECK(!DecodeExlapReply(reply, 27, &enabled));
    CHECK(DecodeExlapReply(exlap, 8, &enabled) && enabled);
    exlap[7] = 2;
    CHECK(DecodeExlapReply(exlap, 8, &enabled) && !enabled);
    exlap[1] = 10;
    CHECK(!DecodeExlapReply(exlap, 8, &enabled));
    exlap[1] = 2;
    CHECK(DecodeExlapReply(exlap, 2, &enabled) && enabled);
    CHECK_EQ(reply[11], 4);
}

static void test_factory_reset_commands() {
    for (int row = -1; row < 10; ++row) {
        CHECK_EQ(FactoryResetAvailable(row, true, false, true, false), row == 1 || (row >= 3 && row <= 8));
        CHECK_EQ(FactoryResetAvailable(row, false, true, false, true), row >= 3 && row <= 6);
    }
    CHECK(!FactoryResetAvailable(7, false, false, true, false));
    CHECK(!FactoryResetAvailable(7, true, true, true, false));
    CHECK(!FactoryResetAvailable(8, true, false, false, false));
    CHECK(!FactoryResetAvailable(8, true, false, true, true));
    CHECK(!FactoryResetAvailable(1, true, false, true, true));
    CHECK(!FactoryResetAvailable(1, true, true, true, false));
    const uint8_t media[] = {0x71, 4, 0, 0};
    const uint8_t phone[] = {0x71, 7, 0, 0};
    const uint8_t sound[] = {0x3e, 0, 0, 2, 0x16, 0};
    const uint8_t name[] = {0x22, 0x3e, 0, 9, 8, 'V', 'W', ' ', 'R', 'a', 'd', 'i', 'o'};
    CHECK(!memcmp(kFactoryMedia, media, sizeof(media)));
    CHECK(!memcmp(kFactoryPhone, phone, sizeof(phone)));
    CHECK(!memcmp(kFactorySound, sound, sizeof(sound)));
    CHECK(!memcmp(kFactoryRadioName, name, sizeof(name)));
    CHECK_EQ(kFactoryBtName[5], 0x0b);
    CHECK_EQ(kFactoryBtName[10], 40);
    for (unsigned i = 11; i < sizeof(kFactoryBtName); ++i) CHECK_EQ(kFactoryBtName[i], 0);
    CHECK_EQ(kFactoryPreferList[5], 0x5b);
    CHECK_EQ((kFactoryPreferList[9] << 8) | kFactoryPreferList[10], 10 * 72);
    CHECK_EQ((kFactoryPreferList[2] << 8) | kFactoryPreferList[3], 10 * 72 + 7);
    for (unsigned i = 11; i < sizeof(kFactoryPreferList); ++i) CHECK_EQ(kFactoryPreferList[i], 0);
    CHECK_EQ(kFactoryCmList[0], 0x82);
    CHECK_EQ(kFactoryCmList[1], 9);
    CHECK_EQ((kFactoryCmList[2] << 8) | kFactoryCmList[3], 10 * 51);
    for (unsigned i = 4; i < sizeof(kFactoryCmList); ++i) CHECK_EQ(kFactoryCmList[i], 0);
}

static void test_setup_newblk_language_decision() {
    // VPSSProxy::RecieveVmfMsg 0x001c5a90, block 0x4b: status 0 is a good
    // read, statuses with a bit in 0x3ec fail, 1 / 4 / >= 10 are ignored.
    CHECK_EQ(ClassifyPssReadStatus(0), kPssReadOk);
    CHECK_EQ(ClassifyPssReadStatus(1), kPssReadIgnored);
    CHECK_EQ(ClassifyPssReadStatus(4), kPssReadIgnored);
    CHECK_EQ(ClassifyPssReadStatus(10), kPssReadIgnored);
    const uint8_t failed[7] = {2, 3, 5, 6, 7, 8, 9};
    for (int i = 0; i < 7; ++i) CHECK_EQ(ClassifyPssReadStatus(failed[i]), kPssReadFailed);
    // Read failure: region 1 unless the App-Connect coding is region mode 2;
    // then 0xff on platform 1, else 0.
    CHECK_EQ(SetupNewBlkFailedRegion(1, 1), 1);
    CHECK_EQ(SetupNewBlkFailedRegion(0, 0), 1);
    CHECK_EQ(SetupNewBlkFailedRegion(2, 1), 0xff);
    CHECK_EQ(SetupNewBlkFailedRegion(2, 0), 0);
    CHECK_EQ(SetupNewBlkFailedRegion(2, 2), 0);
    // Region -> language (0x000509b0): 0..4 map to themselves.
    int lang = -1;
    for (int r = 0; r <= 4; ++r) {
        CHECK(RegionToLanguage(static_cast<uint8_t>(r), 1, 0, &lang));
        CHECK_EQ(lang, r);
    }
    // Other regions except 0xff keep the language.
    CHECK(!RegionToLanguage(5, 2, 0, &lang));
    CHECK(!RegionToLanguage(0xfe, 2, 0, &lang));
    // 0xff without coding region 2: country 9 -> 1 (zh_CN), else 0 (en_US).
    CHECK(RegionToLanguage(0xff, 1, 9, &lang));
    CHECK_EQ(lang, 1);
    CHECK(RegionToLanguage(0xff, 1, 0, &lang));
    CHECK_EQ(lang, 0);
    // 0xff with coding region 2: country 0x0d -> 3, 0x15 / 6 -> 2,
    // 5 / 0x13 -> 4, else 0.
    const uint8_t country[7] = {0x0d, 0x15, 0x06, 0x05, 0x13, 0x09, 0x00};
    const int expect[7] = {3, 2, 2, 4, 4, 0, 0};
    for (int i = 0; i < 7; ++i) {
        CHECK(RegionToLanguage(0xff, 2, country[i], &lang));
        CHECK_EQ(lang, expect[i]);
    }
    CHECK(!RegionToLanguage(0, 1, 0, 0));

    const int codes[] = {2, 0x17, 0x1a, 0x10, 0x14};
    for (int slot = 0; slot < 5; ++slot) {
        CHECK_EQ(BapLanguageCode(slot, 2, 2), codes[slot]);
        CHECK_EQ(BapLanguageCode(slot, 1, 2), slot < 2 ? codes[slot] : 0);
        CHECK_EQ(BapLanguageCode(slot, 2, 1), 0);
    }
    CHECK_EQ(BapLanguageCode(-1, 2, 2), 0);
    CHECK_EQ(BapLanguageCode(5, 2, 2), 0);
    CHECK(!VehicleLanguageChanged(0, 1, 1, 9, 0, &lang));
    CHECK(!VehicleLanguageChanged(0xff, 1, 0, 9, 0, &lang));
    CHECK(!VehicleLanguageChanged(0xff, 1, 1, 9, 1, &lang));
    CHECK(!VehicleLanguageChanged(0xff, 1, 1, 3, 1, &lang));
    CHECK(VehicleLanguageChanged(0xff, 1, 1, 2, 1, &lang));
    CHECK_EQ(lang, 0);
    CHECK(VehicleLanguageChanged(0xff, 2, 1, 0x0d, 0, &lang));
    CHECK_EQ(lang, 3);
    // OnSendPSSReadSystemSetupStatusRequest 0x001c3ce0: group 0x8c, sub 0,
    // length 6, read block 0x4b of PSS group 0x72.
    const uint8_t req[10] = {0x8c, 0x00, 0x00, 0x06, 0x72, 0x4b, 0x00, 0x00, 0x00, 0x14};
    for (int i = 0; i < 10; ++i) CHECK_EQ(kPssReadSystemSetupMsg[i], req[i]);
    const uint8_t subfolder_read[10] = {0x8c, 0, 0, 6, 0x72, 0x4f, 0, 0, 0, 1};
    for (int i = 0; i < 10; ++i) CHECK_EQ(kPssReadMediaSubfolderMsg[i], subfolder_read[i]);
    // OnSendPSSWriteMediaSubfolderincRequest 0x001c4048: group 0x8c, sub 1,
    // length 8, write block 0x4f of PSS group 0x72: {01, value}.
    for (int v = 0; v < 2; ++v) {
        const uint8_t expect_w[12] = {0x8c, 0x01, 0x00, 0x08, 0x72, 0x4f, 0x00, 0x00, 0x00, 0x00, 0x01,
                                      static_cast<uint8_t>(v)};
        uint8_t w[12];
        memset(w, 0xee, sizeof(w));
        BuildPssWriteMediaSubfolderincMsg(static_cast<uint8_t>(v), w);
        for (int i = 0; i < 12; ++i) CHECK_EQ(w[i], expect_w[i]);
    }
}

static void test_setup_read_retry_on_not_ready() {
    // pss answers status 10 while its NVM is not loaded yet (DAT_0002b8b2
    // == 0 in handle_pss_read_req, pss 0x9a78). DEVIATION: ours re-sends
    // the 0x4b read, at most kSetupReadMaxRetries times per fresh request.
    CHECK_EQ(kPssStatusNotReady, 10);
    CHECK_EQ(kSetupReadMaxRetries, 50);   // 50 x 200 ms = 10 s
    CHECK_EQ(kSetupReadRetryMs, 200);
    CHECK(ShouldRetrySetupRead(kPssStatusNotReady, 0));
    CHECK(ShouldRetrySetupRead(kPssStatusNotReady, kSetupReadMaxRetries - 1));
    CHECK(!ShouldRetrySetupRead(kPssStatusNotReady, kSetupReadMaxRetries));
    // Real answers (good read, failed read, ignored statuses) never retry.
    const uint8_t final_status[6] = {0, 1, 4, 8, 9, 11};
    for (int i = 0; i < 6; ++i) CHECK(!ShouldRetrySetupRead(final_status[i], 0));
}

static void test_setup_read_retry_state_resets() {
    SetupReadRetryState st;
    st.retries = 7;
    st.gave_up = true;
    ResetSetupReadRetry(&st);
    CHECK_EQ(st.retries, 0);
    CHECK(!st.gave_up);

    // First status 10 starts retrying (logged), later ones keep retrying.
    CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadRetryFirst);
    CHECK_EQ(st.retries, 1);
    for (int i = 1; i < kSetupReadMaxRetries; ++i) {
        CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadRetry);
    }
    CHECK_EQ(st.retries, kSetupReadMaxRetries);
    // The bound is reached: give up once, with the real retry count.
    CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadGiveUp);
    CHECK(st.gave_up);
    CHECK_EQ(st.retries, kSetupReadMaxRetries);
    CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadNoRetry);

    // A fresh OnSendPSSReadSystemSetupStatusRequest starts over.
    ResetSetupReadRetry(&st);
    CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadRetryFirst);
    CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadRetry);

    // Any other reply ends the episode and resets: a later status 10 (pss
    // restarted) retries from the start again.
    CHECK_EQ(OnSetupReadReply(&st, 8), kSetupReadNoRetry);
    CHECK_EQ(st.retries, 0);
    CHECK(!st.gave_up);
    CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadRetryFirst);
    for (int i = 1; i < kSetupReadMaxRetries; ++i) OnSetupReadReply(&st, kPssStatusNotReady);
    CHECK_EQ(OnSetupReadReply(&st, kPssStatusNotReady), kSetupReadGiveUp);
    CHECK_EQ(OnSetupReadReply(&st, 0), kSetupReadNoRetry);
    CHECK(!st.gave_up);
    CHECK_EQ(st.retries, 0);

    CHECK_EQ(OnSetupReadReply(0, kPssStatusNotReady), kSetupReadNoRetry);
    ResetSetupReadRetry(0);
}

// 8-byte PS in, 8 bytes out (embedded NULs compared too).
#define CHECK_PS(in, want)                                                     \
    do {                                                                       \
        uint8_t ps_[8];                                                        \
        memcpy(ps_, (in), 8);                                                  \
        NormalizeTunerPs(ps_);                                                 \
        CHECK(memcmp(ps_, (want), 8) == 0);                                    \
    } while (0)

static void test_tuner_ps_normalize() {
    CHECK_PS("  BBC R1", "BBC R1\0\0");
    CHECK_PS("        ", "\0\0\0\0\0\0\0\0");
    CHECK_PS("  X  Y  ", "X  Y\0\0\0\0");
    CHECK_PS("ANTENNE ", "ANTENNE\0");
    // A NUL ends the leading-space skip like any other byte (stock loop).
    CHECK_PS(" \0AB    ", "\0AB\0\0\0\0\0");
}

static void test_amfm_decoders_short_input() {
    uint8_t out[kAmfmListMaxLen]; uint16_t n = 0;
    const uint8_t st[3] = {0x3d, 0x10, 0x27};                    // 2 of 14 payload bytes
    CHECK(DecodeAmfmMsg(st, 3, 0, out, &n)); CHECK_EQ(n, kAmfmStatusLen); CHECK_EQ(out[2], 0);
    CHECK_EQ(out[0], 0x10); CHECK_EQ(out[1], 0x27); CHECK_EQ(out[13], 0);
    uint8_t lst[2 + 12 + 5] = {0x40, 0x01};                      // one entry + 5 stray bytes
    CHECK(DecodeAmfmMsg(lst, sizeof(lst), 0, out, &n)); CHECK_EQ(n, 1 + 12);   // item byte dropped, partial entry dropped
    CHECK(!DecodeAmfmMsg(0, 5, 0, out, &n));
    CHECK(!DecodeAmfmMsg(st, 0, 0, out, &n));
    CHECK(!DecodeAmfmMsg(st, 3, 0, 0, &n));
    CHECK(!DecodeAmfmMsg(st, 3, 0, out, 0));

    // Item byte only: an all-zero record.
    CHECK(DecodeAmfmMsg(st, 1, 0, out, &n)); CHECK_EQ(n, kAmfmStatusLen); CHECK_EQ(out[0], 0);
    const uint8_t lst_short[1] = {0x40};
    CHECK(DecodeAmfmMsg(lst_short, 1, 0, out, &n)); CHECK_EQ(n, 0);

    // Fixed records are cut at their size.
    uint8_t presets[1 + kAmfmPresetsLen + 4];
    memset(presets, 0xab, sizeof(presets));
    presets[0] = 0x3f;
    CHECK(DecodeAmfmMsg(presets, sizeof(presets), 0, out, &n)); CHECK_EQ(n, kAmfmPresetsLen);
    CHECK_EQ(out[kAmfmPresetsLen - 1], 0xab);
    const uint8_t ext[3] = {0x42, 1, 2};
    CHECK(DecodeAmfmMsg(ext, 3, 0, out, &n)); CHECK_EQ(n, kAmfmExtLen); CHECK_EQ(out[1], 2); CHECK_EQ(out[2], 0);
    const uint8_t info[2] = {0x3b, 7};
    CHECK(DecodeAmfmMsg(info, 2, 0, out, &n)); CHECK_EQ(n, kAmfmInfoLen); CHECK_EQ(out[0], 7);

    // Items the stock switch does not handle are dropped (not forwarded).
    const uint8_t unknown[2] = {0x45, 0};
    CHECK(!DecodeAmfmMsg(unknown, 2, 0, out, &n));
}

static void test_amfm_ps_fields() {
    uint8_t out[kAmfmListMaxLen]; uint16_t n = 0;
    // 0x3d: [0x3d, freq_lo, freq_hi, ps[8], band, preset, state, 0]; PS at
    // payload +2 (raw +3), band at payload [10] (raw [11]).
    uint8_t st[15] = {0x3d, 0x2e, 0x22, ' ', ' ', 'B', 'B', 'C', ' ', ' ', ' ', 0, 1, 1, 0};
    CHECK(DecodeAmfmMsg(st, sizeof(st), 0, out, &n));
    CHECK(memcmp(out + 2, "BBC\0\0\0\0\0", 8) == 0);
    CHECK_EQ(out[10], 0);
    st[11] = 3;  // AM: the PS bytes pass through
    CHECK(DecodeAmfmMsg(st, sizeof(st), 0, out, &n));
    CHECK(memcmp(out + 2, "  BBC   ", 8) == 0);

    // 0x3b: the PS at payload +2 passes through (the proxy trims it only
    // while ETM 0x00207eb4 reports 1).
    uint8_t info[1 + kAmfmInfoLen] = {0x3b, 0, 0, ' ', 'R', 'T', 'L', ' ', ' ', ' ', ' '};
    CHECK(DecodeAmfmMsg(info, sizeof(info), 0, out, &n));
    CHECK(memcmp(out + 2, " RTL    ", 8) == 0);

    // 0x40 FM list ([1] == 1): every whole 12-byte entry has its PS at +3.
    uint8_t lst[2 + 24 + 7];
    memset(lst, ' ', sizeof(lst));
    lst[0] = 0x40; lst[1] = 0x01;
    memcpy(lst + 2 + 3, " SWR3   ", 8);
    memcpy(lst + 14 + 3, "  NDR 2 ", 8);
    CHECK(DecodeAmfmMsg(lst, sizeof(lst), 0, out, &n)); CHECK_EQ(n, 1 + 24);
    CHECK_EQ(out[0], 1);
    CHECK(memcmp(out + 1 + 3, "SWR3\0\0\0\0", 8) == 0);
    CHECK(memcmp(out + 13 + 3, "NDR 2\0\0\0", 8) == 0);
    CHECK_EQ(out[1 + 11], ' ');  // byte after the PS untouched
    // AM list ([1] != 1): whole entries copied, PS untouched.
    lst[1] = 0x02;
    CHECK(DecodeAmfmMsg(lst, sizeof(lst), 0, out, &n)); CHECK_EQ(n, 1 + 24);
    CHECK(memcmp(out + 1 + 3, " SWR3   ", 8) == 0);
}

static void test_amfm_status_drop_rule() {
    uint8_t out[kAmfmListMaxLen]; uint16_t n = 0;
    // payload [12] (raw [13]) is the incoming tuner state.
    uint8_t st[15] = {0x3d, 0x2e, 0x22, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 0, 1, 0x0d, 0};
    // proxy_state 0x0c, [12] = 0x0d -> dropped; [12] = 0x0e -> kept; proxy_state 0 -> kept.
    CHECK(!DecodeAmfmMsg(st, sizeof(st), 0x0c, out, &n));
    st[13] = 0x0e;
    CHECK(DecodeAmfmMsg(st, sizeof(st), 0x0c, out, &n));
    st[13] = 0x0d;
    CHECK(DecodeAmfmMsg(st, sizeof(st), 0, out, &n));
    // proxy_state 0x0d behaves like 0x0c; the compare is unsigned (0x0b kept).
    st[13] = 0x0c;
    CHECK(!DecodeAmfmMsg(st, sizeof(st), 0x0d, out, &n));
    st[13] = 0x0b;
    CHECK(DecodeAmfmMsg(st, sizeof(st), 0x0d, out, &n));
    // The rule is 0x3d only.
    st[0] = 0x3e; st[13] = 0x0d;
    CHECK(DecodeAmfmMsg(st, sizeof(st), 0x0c, out, &n));
}

static void test_media_decode_bounds_and_ballache() {
    uint8_t raw[0x30] = {0x12}; MediaDecodedEvent ev;
    CHECK(DecodeMediaMsg(0x2a,2,raw,sizeof(raw),&ev)); CHECK_EQ(ev.item,0x12);
    raw[0]=0x0b; MediaPlayTime pt; uint8_t pending=3;
    CHECK(!DecodeMediaPlayTime(raw,9,&pt));
    uint8_t tm[10]={0x0b,0,0,0,0,0,1,1,2,4};
    const uint8_t long_track[] = {0x0b, 1, 2, 3, 0, 1, 4, 1, 1, 0};
    CHECK(DecodeMediaPlayTime(long_track, sizeof(long_track), &pt));
    // opt/media 0x00016248: position at +1..3, total (0x00012c7c) at +4..6.
    CHECK_EQ(pt.elapsed_seconds, 258u * 60 + 3);
    CHECK_EQ(pt.total_seconds, 64u);
    CHECK(DecodeMediaPlayTime(tm,sizeof(tm),&pt)); CHECK(!ShouldAcceptMediaPlayTime(&pending,pt));
    tm[9]=3; CHECK(DecodeMediaPlayTime(tm,sizeof(tm),&pt)); CHECK(ShouldAcceptMediaPlayTime(&pending,pt)); CHECK_EQ(pending,0);
    uint8_t browse[0x29]={0x12}; browse[0x28]=0x7f;
    CHECK(DecodeMediaMsg(0x2a,2,browse,sizeof(browse),&ev)); CHECK_EQ(ev.len,sizeof(browse));
    CHECK_EQ(ev.data[0x28],0x7f); CHECK_EQ(ev.data[0x29],0); CHECK_EQ(ev.data[0xd48],0);
    const uint8_t mount_path[] = {0x23, 2, 2, '/', 'm'};
    CHECK(DecodeMediaMsg(0x2a, 2, mount_path, sizeof(mount_path), &ev));
    CHECK(!DecodeMediaMsg(0x2a, 2, mount_path, sizeof(mount_path) - 1, &ev));
    uint8_t window_reply[0x29 + 0xa8 + 1] = {0x12, 3, 0, 0, 0, 30, 0, 20, 0};
    window_reply[17] = 2;
    MediaBrowseWindow window;
    CHECK(DecodeMediaBrowseWindow(window_reply, sizeof(window_reply), &window));
    CHECK_EQ(window.device, 3);
    CHECK_EQ(window.total, 30u);
    CHECK_EQ(window.start, 20u);
    CHECK_EQ(window.count, 1u);
    window_reply[7] = 31;
    CHECK(!DecodeMediaBrowseWindow(window_reply, sizeof(window_reply), &window));
    uint8_t tag[16]={0x0f,1,0,1,0,1,0,1,0,1,0,0,0,0,'t','a'}; MediaTagInfo tags;
    CHECK(!DecodeMediaTagInfo(tag,sizeof(tag),&tags));
    uint8_t name[10]={0x10,1,0,1,0,1,0,0,'f','n'}; MediaNameInfo names;
    CHECK(DecodeMediaNameInfo(name,sizeof(name),&names)); CHECK_EQ(names.file[0],'f'); CHECK_EQ(names.folder[0],'n');
    const uint8_t items[]={0,1,2,3,4,5,6,7,8,0x0b,0x0d,0x0e,0x0f,0x10,0x11,0x12,0x15,0x16,0x17,0x19,0x1a,0x1b,0x1f,0x23,0x30,0x35};
    for(unsigned i=0;i<sizeof(items);++i){uint8_t short_msg[1]={items[i]};CHECK(!DecodeMediaMsg(0x2a,2,short_msg,sizeof(short_msg),&ev));}
}

static void test_media_subsystem_event_translation() {
    MediaSubsystemEvent event = {0, 0, 0};
    const uint8_t mounted[3] = {0x1b, 1, 3};
    CHECK(DecodeMediaSubsystemEvent(mounted, sizeof(mounted), &event));
    CHECK_EQ(event.kind, 10);
    CHECK_EQ(event.arg1, 1);
    CHECK_EQ(event.arg2, 3);
    const uint8_t ready[3] = {0x1a, 2, 0};
    CHECK(DecodeMediaSubsystemEvent(ready, sizeof(ready), &event));
    CHECK_EQ(event.kind, 7);
    CHECK_EQ(event.arg1, 2);
    CHECK_EQ(event.arg2, 0);
    const uint8_t removed[2] = {0x17, 3};
    CHECK(DecodeMediaSubsystemEvent(removed, sizeof(removed), &event));
    CHECK_EQ(event.kind, 8);
    CHECK_EQ(event.arg1, 3);
    CHECK_EQ(event.arg2, 0);
    const uint8_t ready_to_activate[2] = {0x16, 1};
    CHECK(DecodeMediaSubsystemEvent(ready_to_activate, sizeof(ready_to_activate), &event));
    CHECK_EQ(event.kind, 1);
    CHECK_EQ(event.arg1, 1);
    CHECK_EQ(event.arg2, 0);
    CHECK(!DecodeMediaSubsystemEvent(mounted, 2, &event));
    CHECK(!DecodeMediaSubsystemEvent(mounted, 0, &event));
    CHECK(!DecodeMediaSubsystemEvent(removed, 1, &event));
    CHECK(!DecodeMediaSubsystemEvent(ready, sizeof(ready), 0));
}

static void test_media_audio_channel_device_mapping() {
    const uint8_t track[] = {5, 0, 2, 1};
    CHECK(MediaEventMatchesAudioSource(5, track, sizeof(track), 5));
    CHECK(!MediaEventMatchesAudioSource(5, track, sizeof(track), 6));
    CHECK(!MediaEventMatchesAudioSource(5, track, sizeof(track) - 1, 5));
    CHECK(AudioChannelMatchesMediaDevice(3, 0));
    CHECK(!AudioChannelMatchesMediaDevice(3, 1));
    CHECK(AudioChannelMatchesMediaDevice(5, 1));
    CHECK(AudioChannelMatchesMediaDevice(6, 3));
    CHECK(AudioChannelMatchesMediaDevice(7, 2));
    CHECK(!AudioChannelMatchesMediaDevice(4, 1));
    CHECK(!AudioChannelMatchesMediaDevice(8, 3));
}

static void test_actual_media_channel_bookkeeping() {
    CHECK_EQ(NextActualMediaAudioChannel(1, 3), 3);
    CHECK_EQ(NextActualMediaAudioChannel(5, 6), 6);
    CHECK_EQ(NextActualMediaAudioChannel(6, 9), 6);  // non-media source leaves it intact
    CHECK_EQ(NextActualMediaAudioChannel(6, 0x10), 0x10);
    CHECK_EQ(NextActualMediaAudioChannel(0x10, 4), 4);  // AUX is a media source
}

static void test_media_events_follow_active_audio_source() {
    const uint8_t playmode[] = {0x0d, 0x02, 1};
    const uint8_t tags[] = {0x0f, 1};
    const uint8_t names[] = {0x10, 3};
    const uint8_t playtime[] = {0x0b, 0, 0, 0, 0, 0, 0, 1, 0, 0};
    CHECK(MediaEventMatchesAudioSource(0x0d, playmode, sizeof(playmode), 5));
    CHECK(!MediaEventMatchesAudioSource(0x0d, playmode, sizeof(playmode), 6));
    CHECK(MediaEventMatchesAudioSource(0x0f, tags, sizeof(tags), 5));
    CHECK(!MediaEventMatchesAudioSource(0x0f, tags, sizeof(tags), 6));
    CHECK(MediaEventMatchesAudioSource(0x10, names, sizeof(names), 6));
    CHECK(MediaEventMatchesAudioSource(0x0b, playtime, sizeof(playtime), 3));
    CHECK(!MediaEventMatchesAudioSource(0x0b, playtime, sizeof(playtime), 5));
}

static MediaRxContext MediaCtx(uint8_t audio_mode, uint8_t actual, uint8_t browse) {
    MediaRxContext ctx = {};
    ctx.audio_mode = audio_mode;
    ctx.actual_channel = actual;
    ctx.browse_device = browse;
    return ctx;
}

// Constructor (0x000d7f74) defaults and clearMediaData (0x000d7dd8) modes.
static void test_media_proxy_state_init_and_clear() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    CHECK_EQ(s.hmi_play_mode, 1);
    CHECK_EQ(s.subfolder_scope, 1);
    CHECK_EQ(s.mount_device, 0xff);
    CHECK_EQ(s.mount_status, 0xff);
    CHECK_EQ(s.ballache, 0);
    s.ballache = 4; s.play_started = 1; s.playing = 1; s.track_number = 9;
    s.has_play_time = true; s.has_tags = true;
    MediaProxyClearMediaData(&s, 3);
    CHECK_EQ(s.ballache, 0);
    CHECK_EQ(s.play_started, 1);
    CHECK_EQ(s.playing, 1);
    MediaProxyClearMediaData(&s, 1);
    CHECK_EQ(s.playing, 0);
    CHECK(!s.has_play_time);
    CHECK(s.has_tags);
    CHECK_EQ(s.track_number, 9u);
    s.ballache = 2;
    MediaProxyClearMediaData(&s, 2);
    CHECK(!s.has_tags);
    CHECK_EQ(s.track_number, 0u);
    CHECK_EQ(s.ballache, 2);
    CHECK_EQ(s.play_started, 1);
    MediaProxyClearMediaData(&s, 0);
    CHECK_EQ(s.ballache, 0);
    CHECK_EQ(s.play_started, 0);
    MediaProxySetDeviceState(&s, 0x06);
    CHECK_EQ(s.device_state, 0x06);
}

// RecieveVmfMsg (0x000d9360) case 0x0b: current-source check, ballache rule, play_started.
static void test_media_proxy_rx_playtime() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    // USB (device 1) plays on channel 5; elapsed 0:05, total 3:00, playing.
    const uint8_t sd_time[10] = {0x0b, 0, 0, 5, 0, 3, 0, 1, 1, 0};
    MediaRxResult r = MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, sd_time, sizeof(sd_time));
    CHECK(r.forward_control);
    CHECK(r.forward_display);
    CHECK(s.has_play_time);
    CHECK_EQ(s.play_time.elapsed_seconds, 5u);
    CHECK_EQ(s.play_time.total_seconds, 180u);
    CHECK_EQ(s.playing, 1);
    CHECK_EQ(s.position_valid, 1);
    CHECK_EQ(s.play_started, 1);
    CHECK_EQ(s.playtime_seen, 1);
    // SD (device 2) reply while USB is the source: control only, no state.
    const uint8_t usb_time[10] = {0x0b, 0, 0, 9, 0, 4, 0, 1, 2, 0};
    r = MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, usb_time, sizeof(usb_time));
    CHECK(r.forward_control);
    CHECK(!r.forward_display);
    CHECK_EQ(s.play_time.elapsed_seconds, 5u);
    // Pending seek index 3: stale replies drop, the matching one clears it.
    s.ballache = 3;
    const uint8_t stale[10] = {0x0b, 0, 0, 6, 0, 3, 0, 1, 1, 2};
    r = MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, stale, sizeof(stale));
    CHECK(!r.forward_control);
    CHECK(!r.forward_display);
    CHECK_EQ(s.play_time.elapsed_seconds, 5u);
    const uint8_t fresh[10] = {0x0b, 0, 1, 0, 0, 3, 0, 0, 1, 3};
    r = MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, fresh, sizeof(fresh));
    CHECK(r.forward_display);
    CHECK_EQ(s.ballache, 0);
    CHECK_EQ(s.play_time.elapsed_seconds, 60u);
    CHECK_EQ(s.playing, 0);
    // iPod (channel 6) only counts as started once the total time is known.
    MediaProxyStateInit(&s);
    const uint8_t locks[] = {0x31, 1, 2};
    CHECK(MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, locks, 3).forward_display);
    CHECK_EQ(s.ipod_browse_lock, 1);
    CHECK_EQ(s.ipod_seek_lock, 2);
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, locks, 2).forward_display);
    const uint8_t ipod_zero[10] = {0x0b, 0, 0, 1, 0, 0, 0, 1, 3, 0};
    MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, ipod_zero, sizeof(ipod_zero));
    CHECK_EQ(s.play_started, 0);
    const uint8_t ipod_run[10] = {0x0b, 0, 0, 1, 0, 3, 0, 1, 3, 0};
    MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, ipod_run, sizeof(ipod_run));
    CHECK_EQ(s.play_started, 1);
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, ipod_run, 9).forward_control);
}

// Cases 0x0d / 0x0e / 0x05 / 0x1f / 0x1a / 0x1b.
static void test_emergency_call_keeps_media_quiet() {
    MediaProxyState state;
    MediaProxyStateInit(&state);
    MediaRxContext ctx = MediaCtx(5, 5, 0);
    ctx.ecall_muted = true;
    const uint8_t mode[] = {0x0d, 0x50, 1};
    CHECK(!MediaProxyApplyRx(&state, ctx, 0x2a, 2, mode, sizeof(mode)).forward_display);
    CHECK_EQ(state.play_mode, 0x50);

    const uint8_t time[] = {0x0b, 0, 0, 1, 0, 1, 50, 1, 1, 3};
    state.ballache = 3;
    CHECK(MediaProxyApplyRx(&state, ctx, 0x2a, 2, time, sizeof(time)).pause_for_ecall);
    state.ballache = 4;
    CHECK(!MediaProxyApplyRx(&state, ctx, 0x2a, 2, time, sizeof(time)).pause_for_ecall);
    state.ballache = 0;
    ctx.ecall_muted = false;
    CHECK(!MediaProxyApplyRx(&state, ctx, 0x2a, 2, time, sizeof(time)).pause_for_ecall);
}

static void test_media_proxy_rx_modes_and_mount() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    const uint8_t play[3] = {0x0d, 0x50, 1};
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, play, sizeof(play)).forward_display);
    CHECK_EQ(s.play_mode, 0x50);
    CHECK_EQ(s.play_started, 1);
    // STOCK: stop (0x30) on USB / SD clears play_started, keeps the mode.
    const uint8_t stop[3] = {0x0d, 0x30, 1};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, stop, sizeof(stop));
    CHECK_EQ(s.play_mode, 0x50);
    CHECK_EQ(s.play_started, 0);
    const uint8_t pause[3] = {0x0d, 0x20, 1};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, pause, sizeof(pause));
    CHECK_EQ(s.play_mode, 0x20);
    CHECK_EQ(s.play_started, 0);
    const uint8_t other_dev[3] = {0x0d, 0x50, 2};
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, other_dev, sizeof(other_dev)).forward_display);
    CHECK_EQ(s.play_mode, 0x20);
    const uint8_t automode[3] = {0x0e, 4, 1};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, automode, sizeof(automode));
    CHECK_EQ(s.auto_mode, 4);
    const uint8_t track[4] = {0x05, 0x01, 0x02, 1};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, track, sizeof(track));
    CHECK_EQ(s.track_number, 0x102u);
    const uint8_t scope[2] = {0x1f, 0};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, scope, sizeof(scope));
    CHECK_EQ(s.subfolder_scope, 0);
    const uint8_t error[3] = {0x1a, 2, 7};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, error, sizeof(error));
    CHECK_EQ(s.error_type[2], 7);
    const uint8_t mount[3] = {0x1b, 3, 1};
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, mount, sizeof(mount)).forward_control);
    CHECK_EQ(s.mount_device, 3);
    CHECK_EQ(s.mount_status, 1);
    CHECK_EQ(s.device_mount_status[3], 1u);
    const uint8_t mount_path[5] = {0x23, 2, 2, '/', 'm'};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, mount_path, sizeof(mount_path));
    CHECK_EQ(s.mount_path_valid, 1);
    CHECK_EQ(s.mount_path_len, 2);
    CHECK_EQ(s.mount_path[1], 'm');
}

// Case 0x17: per-device cleanup and clearMediaData for the active medium.
static void test_media_proxy_rx_device_removed() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    s.ballache = 2; s.play_started = 1; s.has_tags = true; s.playtime_seen = 1;
    s.device_mount_status[1] = 1; s.device_mount_status[2] = 1; s.mount_status = 1;
    s.mount_path_valid = 1;
    // SD (device 2) leaves while USB (channel 5) plays: USB data stays.
    const uint8_t usb_gone[2] = {0x17, 2};
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, usb_gone, sizeof(usb_gone)).forward_control);
    CHECK_EQ(s.mount_status, 0);
    CHECK_EQ(s.removed_after_playtime, 1);
    CHECK_EQ(s.device_mount_status[2], 0u);
    CHECK_EQ(s.mount_path_valid, 0);
    CHECK(s.has_tags);
    CHECK_EQ(s.ballache, 2);
    // USB (device 1) leaves while active: media data cleared.
    const uint8_t sd_gone[2] = {0x17, 1};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, sd_gone, sizeof(sd_gone));
    CHECK_EQ(s.device_mount_status[1], 0u);
    CHECK(!s.has_tags);
    CHECK_EQ(s.ballache, 0);
    CHECK_EQ(s.play_started, 0);
    // iPod (device 3) also drops the iAP and same-file flags.
    s.iap_active = 1; s.same_file_check = 1;
    const uint8_t ipod_gone[2] = {0x17, 3};
    MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, ipod_gone, sizeof(ipod_gone));
    CHECK_EQ(s.iap_active, 0);
    CHECK_EQ(s.same_file_check, 0);
}

static void test_media_proxy_rx_device_name() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    const MediaRxContext ctx = MediaCtx(7, 7, 0);
    const uint8_t sd_name[] = {0x24, 2, 0, 3, 0, 'S', 'D', '1'};
    CHECK(!MediaProxyApplyRx(&s, ctx, 0x2a, 2, sd_name, sizeof(sd_name) - 1).forward_display);
    CHECK_EQ(s.device_names[2].length, 0);
    CHECK(MediaProxyApplyRx(&s, ctx, 0x2a, 2, sd_name, sizeof(sd_name)).forward_display);
    CHECK_EQ(s.device_names[2].length, 3);
    CHECK(strcmp(s.device_names[2].bytes, "SD1") == 0);
    const uint8_t removed[] = {0x17, 2};
    MediaProxyApplyRx(&s, ctx, 0x2a, 2, removed, sizeof(removed));
    CHECK_EQ(s.device_names[2].bytes[0], '\0');
    CHECK_EQ(s.device_names[2].length, 0);
}

// Case 0x10 field order (file name first) and the iPod same-file tag reset.
static void test_media_proxy_rx_names() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    const uint8_t names[11] = {0x10, 1, 0, 2, 0, 1, 0, 0, 'f', 'n', 'd'};
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, names, sizeof(names)).forward_display);
    CHECK(s.has_names);
    CHECK_EQ(s.names.file_len, 2);
    CHECK_EQ(s.names.file[1], 'n');
    CHECK_EQ(s.names.folder_len, 1);
    CHECK_EQ(s.names.folder[0], 'd');
    // Stock drops the message when len <= 7 + both lengths.
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, names, 10).forward_control);
    // iPod: a new file name with item 0x36 set resets the cached tags.
    MediaProxyStateInit(&s);
    const uint8_t same_file[2] = {0x36, 1};
    MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, same_file, sizeof(same_file));
    CHECK_EQ(s.same_file_check, 1);
    s.has_tags = true; s.tags.title_len = 5; s.tags.title[0] = 'x';
    const uint8_t ipod_names[11] = {0x10, 3, 0, 2, 0, 1, 0, 0, 'f', 'n', 'd'};
    MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, ipod_names, sizeof(ipod_names));
    CHECK_EQ(s.tags.title_len, 1);
    CHECK_EQ(s.tags.album_len, 1);
    CHECK_EQ(s.tags.artist_len, 1);
    CHECK_EQ(s.tags.title[0], 0);
    s.tags.title_len = 5;
    MediaProxyApplyRx(&s, MediaCtx(6, 6, 0), 0x2a, 2, ipod_names, sizeof(ipod_names));
    CHECK_EQ(s.tags.title_len, 5);  // same file: tags kept
}

// Group routing, browse replies and the browse-device guard.
static void test_media_proxy_rx_routing_and_browse() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    const uint8_t one[1] = {0};
    MediaRxResult r = MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x70, 2, one, sizeof(one));
    CHECK(r.notify_play_mode);
    CHECK(r.forward_control);
    CHECK(r.forward_display);
    r = MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x70, 3, one, sizeof(one));
    CHECK(!r.notify_play_mode);
    CHECK(r.forward_display);
    s.iap_active = 1;
    r = MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x20, 8, one, sizeof(one));
    CHECK(!r.forward_control);
    CHECK_EQ(s.iap_active, 0);
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 1, one, 0).forward_control);
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 1, one, sizeof(one)).forward_control);
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, one, 0).forward_control);
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x41, 2, one, sizeof(one)).forward_control);
    // Unknown items are forwarded untouched.
    const uint8_t unknown[3] = {0x18, 0, 0x20};  // DEVICE_LOAD_MODE_RET
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, unknown, sizeof(unknown)).forward_display);

    uint8_t path[0xa9];
    memset(path, 0, sizeof(path));
    path[0] = 0x11;
    path[1] = 2;
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, path, sizeof(path)).forward_display);
    CHECK(s.has_browse_path);
    CHECK_EQ(s.browse_path[0], 2);
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(5, 5, 0), 0x2a, 2, path, sizeof(path) - 1).forward_control);

    static uint8_t window[0x29 + 0xa8];
    memset(window, 0, sizeof(window));
    window[0] = 0x12;
    window[1] = 1;  // device 1 (USB)
    window[0x29] = 0xab;
    // Browse screen device 3 shows device 0: device 1 replies are dropped.
    CHECK(!MediaProxyApplyRx(&s, MediaCtx(5, 5, 3), 0x2a, 2, window, sizeof(window)).forward_display);
    CHECK(!s.has_browse_entries);
    CHECK(MediaProxyApplyRx(&s, MediaCtx(5, 5, 1), 0x2a, 2, window, sizeof(window)).forward_display);
    CHECK(s.has_browse_entries);
    CHECK_EQ(s.browse_header[0], 1);
    CHECK_EQ(s.browse_entries[0], 0xab);
    CHECK_EQ(s.browse_entries[0xa8], 0);  // zero-filled past the received entries
}

// TX arithmetic: ballache gating, shuffle / repeat modes, unmount device.
static void test_media_proxy_tx_helpers() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    CHECK_EQ(MediaProxyNextBallache(&s), 0);
    s.play_started = 1;
    CHECK_EQ(MediaProxyNextBallache(&s), 1);
    CHECK_EQ(MediaProxyNextBallache(&s), 2);
    CHECK_EQ(MediaProxyNextModeBallache(&s), 2);  // hmi_play_mode 1 at boot
    s.hmi_play_mode = 0;
    CHECK_EQ(MediaProxyNextModeBallache(&s), 3);
    CHECK_EQ(MediaShuffleMode(0, 5), 4);
    CHECK_EQ(MediaShuffleMode(0, 6), 3);
    CHECK_EQ(MediaShuffleMode(4, 5), 0);
    CHECK_EQ(MediaShuffleMode(3, 6), 9);
    CHECK_EQ(MediaShuffleMode(10, 7), 0);
    CHECK_EQ(MediaShuffleMode(11, 7), 0);
    CHECK_EQ(MediaRepeatMode(8, 5), 7);
    CHECK_EQ(MediaRepeatMode(7, 5), 0);
    CHECK_EQ(MediaRepeatMode(0, 5), 8);
    CHECK_EQ(MediaRepeatMode(0, 6), 0);
    CHECK_EQ(MediaUnmountDevice(1), 1);
    CHECK_EQ(MediaUnmountDevice(2), 2);
    CHECK_EQ(MediaUnmountDevice(4), 3);
    CHECK_EQ(MediaUnmountDevice(3), 0);
    // VControlTask::MediasubsystemNotifyMsg (0x00033fc0) device state: the
    // unmount wait (2 SD, 3 USB, 4 iPod) ends with popup message 5 / 6 / 7
    // once that device is gone; 0x11 (none) and a present device give 0.
    CHECK_EQ(MediaUnmountDoneMessage(2, false, true, true), 5);
    CHECK_EQ(MediaUnmountDoneMessage(2, true, false, false), 0);
    CHECK_EQ(MediaUnmountDoneMessage(3, true, false, true), 6);
    CHECK_EQ(MediaUnmountDoneMessage(3, false, true, false), 0);
    CHECK_EQ(MediaUnmountDoneMessage(4, true, true, false), 7);
    CHECK_EQ(MediaUnmountDoneMessage(4, false, false, true), 0);
    CHECK_EQ(MediaUnmountDoneMessage(0x11, false, false, false), 0);
    // OnPlayOpera (0x000d5b3c) and OnPauseOpera (0x000d5cf0) both reset the
    // VDisplayProxy play context after sending.
    int context = 5;
    CHECK_EQ(MediaTakePlayContext(&context), 5);
    CHECK_EQ(context, 0);
}

// VMediaProxy::GetMediaMountStatus (0x000d8a28): the page's device index
// (0 CD, 1 iPod, 2 USB, 3 SD) -> mount status of that device, 7 while its
// error type is 3, 0 while the device is absent.
static void test_media_proxy_mount_status() {
    MediaProxyState s;
    MediaProxyStateInit(&s);
    s.device_state = 0x02 | 0x04;
    s.device_mount_status[1] = 8;  // USB
    s.device_mount_status[2] = 6;  // SD
    s.device_mount_status[3] = 9;  // iPod (absent)
    CHECK_EQ(MediaProxyGetMountStatus(&s, 2), 8u);
    CHECK_EQ(MediaProxyGetMountStatus(&s, 3), 6u);
    CHECK_EQ(MediaProxyGetMountStatus(&s, 1), 0u);
    CHECK_EQ(MediaProxyGetMountStatus(&s, 0), 0u);
    CHECK_EQ(MediaProxyGetMountStatus(&s, 4), 0u);
    s.error_type[2] = 3;
    CHECK_EQ(MediaProxyGetMountStatus(&s, 3), 7u);
}


// The hard keys each media popup key handler closes its popup on.
static void test_media_popup_key_sets() {
    // Common set (0x00140358 / 0x0020540c / 0x002be87c / 0x00249c1c): RADIO, MEDIA,
    // SETUP, PHONE released (state 4 / 5); VOICE only on platform 2.
    const int keys[] = {1, 2, 4, 5};
    for (int i = 0; i < 4; ++i) {
        CHECK(MediaPopupKeyCloses(kPopupKeysCommon, keys[i], 4, 1));
        CHECK(MediaPopupKeyCloses(kPopupKeysCommon, keys[i], 5, 1));
        CHECK(!MediaPopupKeyCloses(kPopupKeysCommon, keys[i], 1, 1));  // pressed
        CHECK(!MediaPopupKeyCloses(kPopupKeysCommon, keys[i], 6, 1));
    }
    CHECK(!MediaPopupKeyCloses(kPopupKeysCommon, 3, 4, 1));
    CHECK(MediaPopupKeyCloses(kPopupKeysCommon, 3, 4, 2));
    CHECK(!MediaPopupKeyCloses(kPopupKeysCommon, 10, 4, 2));
    CHECK(!MediaPopupKeyCloses(kPopupKeysCommon, 6, 4, 2));  // TUNE_OK
    // Screen 0xca (0x0015f920): VOICE on any platform, and APP.
    CHECK(MediaPopupKeyCloses(kPopupKeysVoiceApp, 3, 5, 1));
    CHECK(MediaPopupKeyCloses(kPopupKeysVoiceApp, 10, 4, 1));
    CHECK(!MediaPopupKeyCloses(kPopupKeysVoiceApp, 7, 4, 1));
    // Screen 0xc9 (0x0015ee2c): APP, VOICE on platform 2 only.
    CHECK(MediaPopupKeyCloses(kPopupKeysApp, 10, 4, 1));
    CHECK(!MediaPopupKeyCloses(kPopupKeysApp, 3, 4, 1));
    CHECK(MediaPopupKeyCloses(kPopupKeysApp, 3, 4, 2));
    // Screen 0xb5 (0x002bcce0): SETUP on the short release only.
    CHECK(MediaPopupKeyCloses(kPopupKeysSetupShort, 4, 4, 1));
    CHECK(!MediaPopupKeyCloses(kPopupKeysSetupShort, 4, 5, 1));
    CHECK(MediaPopupKeyCloses(kPopupKeysSetupShort, 2, 5, 1));
    CHECK(!MediaPopupKeyCloses(kPopupKeysSetupShort, 10, 4, 1));
}

// VPopupCom (screen 0x00): message texts, countdown and timeout actions.
static void test_popup_com_messages() {
    PopupComText t = PopupComMessageText(0xe, 0, false);
    CHECK_EQ(t.line_id[0], 0xd4d8u);  // "Function is not available."
    CHECK_EQ(t.count, 2);
    CHECK_EQ(t.bg_height, 0x5a);
    t = PopupComMessageText(0xe, 0, true);
    CHECK_EQ(t.count, 100);
    t = PopupComMessageText(5, 0, false);
    CHECK_EQ(t.line_id[0], 0x16552u);  // SD card can be removed
    CHECK_EQ(t.count, 5);
    t = PopupComMessageText(8, 1, false);
    CHECK_EQ(t.line_id[0], 0x165e0u);
    CHECK_EQ(t.line_id[1], 0u);
    CHECK_EQ(t.bg_height, 0x5a);
    t = PopupComMessageText(8, 3, false);
    CHECK_EQ(t.line_id[1], 0x1666du);
    CHECK_EQ(t.bg_height, 0x82);
    t = PopupComMessageText(0, 0, false);
    CHECK_STREQ(t.utf8[0], "The media application is");
    CHECK_STREQ(t.utf8[2], "Please wait...");
    CHECK_EQ(t.bg_height, 0xaa);
    t = PopupComMessageText(0xd, 0, true);
    CHECK_STREQ(t.utf8[1], "not be searched or activated.");
    CHECK_EQ(t.bg_height, 0x82);
    CHECK_EQ(PopupComMessageText(2, 0, false).line_id[0], 0x167dbu);
    // 0x10: the Start init shows the text, the countdown re-init does not.
    CHECK_EQ(PopupComMessageText(0x10, 0, false).line_id[0], 0xd37bu);
    CHECK_EQ(PopupComMessageText(0x10, 0, true).line_id[0], 0u);
    CHECK_EQ(PopupComMessageText(0x10, 0, true).count, 5);

    // 0x00142f08: unmount waits resolve by device availability.
    PopupComTimeout r = PopupComOnTimeout(2, false, true, true);
    CHECK_EQ(r.new_message, 5);
    CHECK_EQ(r.show_pop, 0x1d);
    CHECK_EQ(r.close_pop, 0x21);
    r = PopupComOnTimeout(3, false, true, false);
    CHECK_EQ(r.new_message, 9);
    CHECK_EQ(r.show_pop, 0x1e);
    r = PopupComOnTimeout(4, true, true, false);
    CHECK_EQ(r.new_message, 7);
    r = PopupComOnTimeout(0xe, false, false, false);
    CHECK_EQ(r.new_message, 0);
    CHECK_EQ(r.show_pop, 0);
    CHECK_EQ(r.close_pop, 0x16);
    CHECK_EQ(PopupComOnTimeout(0xb, false, false, false).close_pop, 0);
    CHECK_EQ(PopupComPopForMessage(6), 0x1d);
    CHECK_EQ(PopupComPopForMessage(10), 0x1e);
    CHECK_EQ(PopupComPopForMessage(0xf), 0x15);
    CHECK_EQ(PopupComPopForMessage(0x10), 0);
}

// Error-code texts of 0x51, 0xca, 0xc9 and 0x77.
static void test_media_error_popup_texts() {
    MediaErrorText t = MediaErrorPopupText(5, 0);
    CHECK_EQ(t.fmt, 0xd4aau);  // "Error: %1"
    CHECK_EQ(t.arg, 0xd9b8u);  // SD card
    CHECK_EQ(t.bg_height, 0x5a);
    t = MediaErrorPopupText(2, 0);
    CHECK_EQ(t.fmt, 0xd0b4u);  // "%1: No playable files."
    CHECK_EQ(t.arg, 0xd9afu);  // CD ...
    CHECK_EQ(t.fmt2, 0xd0b4u);
    CHECK_EQ(t.arg2, 0xe4u);   // ... overwritten with USB (stock quirk)
    t = MediaErrorPopupText(6, 3);
    CHECK_EQ(t.line2, 0xd142u);
    CHECK_EQ(t.bg_height, 0x82);
    CHECK_EQ(t.fmt2, 0u);
    t = MediaErrorPopupText(8, 0);
    CHECK(t.ok_layout);
    CHECK(!t.tall_layout);
    CHECK_EQ(t.fmt, 0xd8cfu);
    t = MediaErrorPopupText(8, 4);
    CHECK(t.tall_layout);
    CHECK_EQ(t.line2, 0xd917u);
    CHECK_EQ(MediaErrorPopupText(0xb, 0).plain, 0xd41fu);
    CHECK_EQ(MediaErrorPopupText(0xd, 0).plain, 0x1d480u);
    CHECK_EQ(MediaErrorPopupText(0xe, 0).plain, 0x1d51du);
    CHECK_EQ(MediaErrorPopupText(0xe, 5).bg_height, 0);
    CHECK_EQ(MediaErrorPopupText(0, 0).fmt, 0u);

    CHECK_EQ(NoAudioFilesDeviceName(6), 0xd9b8u);
    CHECK_EQ(NoAudioFilesDeviceName(4), 0xe4u);
    CHECK_EQ(NoAudioFilesDeviceName(8), 0xdfu);
    CHECK_EQ(NoAudioFilesDeviceName(5), 0u);
    CHECK_EQ(LoadingPopupDeviceName(1), 0xe4u);
    CHECK_EQ(LoadingPopupDeviceName(3), 0xd9b8u);
    CHECK_EQ(LoadingPopupDeviceName(0), 0u);
    CHECK_EQ(ConfirmNoFilesDeviceName(7), 0xdfu);
    CHECK_EQ(ConfirmNoFilesDeviceName(2), 0u);
}

// Popup table key-block column and VDisplayProxy 0x000518b0.
// The Mix / Repeat request popup 0xb5's Activate replays with subfolders.
static void test_mix_repeat_subfolder_replay() {
    const MixRepeatReplay mix = MixRepeatSubfolderReplay(2);
    CHECK(mix.cmd == kReplayShuffle && mix.mode == 4);
    const MixRepeatReplay repeat = MixRepeatSubfolderReplay(3);
    CHECK(repeat.cmd == kReplayRepeat && repeat.mode == 7);
    const uint32_t others[] = {0, 1, 4, 0xffffffffu};
    for (unsigned i = 0; i < sizeof(others) / sizeof(others[0]); ++i) {
        CHECK(MixRepeatSubfolderReplay(others[i]).cmd == kReplayNone);
    }
}

static void test_popup_hard_key_pass_through() {
    CHECK(PopPageBlocksKeys(0x00));
    CHECK(PopPageBlocksKeys(0x6e));
    CHECK(PopPageBlocksKeys(0x5f));
    CHECK(!PopPageBlocksKeys(0x11));
    CHECK(!PopPageBlocksKeys(0x1f));
    CHECK(!PopPageBlocksKeys(0x21));
    CHECK(PopPageBlocksKeys(0xb3));
    CHECK(!PopPageBlocksKeys(0xb4));

    CHECK_EQ(PopupKeyGroup(1, false), 0xd);
    CHECK_EQ(PopupKeyGroup(2, false), 6);
    CHECK_EQ(PopupKeyGroup(4, false), 7);
    CHECK_EQ(PopupKeyGroup(4, true), 10);
    CHECK_EQ(PopupKeyGroup(0xb, false), 2);
    CHECK_EQ(PopupKeyGroup(0xc, false), 0);

    PopupKeyPassInput in;
    in.key = 2;
    in.platform = 1;
    in.group = 6;          // media page
    in.audio_mode = 7;     // SD
    in.popup_blocks = false;
    in.tuner_blocks = false;
    in.page_1f_shown = false;
    in.phone_page_shown = false;
    in.page_67_shown = false;
    CHECK(PopupKeyPasses(in));
    in.audio_mode = 0x10;  // No-Media
    CHECK(PopupKeyPasses(in));
    in.audio_mode = 9;
    CHECK(!PopupKeyPasses(in));
    in.audio_mode = 7;
    in.group = 0xd;        // MEDIA on the tuner page: not its group
    CHECK(!PopupKeyPasses(in));
    in.group = 6;
    in.popup_blocks = true;
    CHECK(!PopupKeyPasses(in));
    in.popup_blocks = false;
    in.page_1f_shown = true;
    CHECK(!PopupKeyPasses(in));
    in.page_1f_shown = false;
    in.page_67_shown = true;
    CHECK(!PopupKeyPasses(in));
    in.page_67_shown = false;
    // RADIO: tuner group, audio modes 1 / 2, tuner page state.
    in.key = 1;
    in.group = 0xd;
    in.audio_mode = 1;
    CHECK(PopupKeyPasses(in));
    in.tuner_blocks = true;
    CHECK(!PopupKeyPasses(in));
    in.tuner_blocks = false;
    in.audio_mode = 3;
    CHECK(!PopupKeyPasses(in));
    // PHONE: blocked by the phone pages.
    in.key = 5;
    in.group = 7;
    CHECK(PopupKeyPasses(in));
    in.phone_page_shown = true;
    CHECK(!PopupKeyPasses(in));
    in.phone_page_shown = false;
    // VOICE: platform 2 and group 1 only; other keys never.
    in.key = 3;
    in.group = 1;
    CHECK(!PopupKeyPasses(in));
    in.platform = 2;
    CHECK(PopupKeyPasses(in));
    in.key = 10;
    CHECK(!PopupKeyPasses(in));
}

static void test_climate_decoders_and_safecode() {
    // SafeCode guards: only active when lockState == 1 && regionMode == 2.
    CHECK(SafeCodeSuppressesScreen(1, 2, 0x1f));
    CHECK(!SafeCodeSuppressesScreen(1, 2, 0x0a));
    CHECK(!SafeCodeSuppressesScreen(1, 1, 0x1f));
    CHECK(!SafeCodeSuppressesScreen(0, 2, 0x1f));
    CHECK(SafeCodeAllowsPopup(1, 2, 0x6f));
    CHECK(SafeCodeAllowsPopup(1, 2, 0x70));
    CHECK(SafeCodeAllowsPopup(1, 2, 0x71));
    CHECK(SafeCodeAllowsPopup(1, 2, 0xa8));
    CHECK(!SafeCodeAllowsPopup(1, 2, 0x8d));
    CHECK(!SafeCodeAllowsPopup(1, 2, 0x1f));
    CHECK(SafeCodeAllowsPopup(0, 2, 0x8d));
    CHECK(SafeCodeAllowsPopup(1, 1, 0x8d));
    CHECK(SafeCodeSuppressesExlap(1, 2));
    CHECK(!SafeCodeSuppressesExlap(1, 1));
    CHECK(!SafeCodeSuppressesExlap(0, 2));

    // Climate RX decoding across selectors 0x27..0xa5.
    CarStatus car;
    memset(&car, 0, sizeof(car));
    const uint8_t p_prof[] = {0x27, 2};
    CHECK(DecodeCarStatus(p_prof, sizeof(p_prof), &car));
    CHECK_EQ(car.climProfile, 2);
    const uint8_t p_auto[] = {0x28, 1};
    CHECK(DecodeCarStatus(p_auto, sizeof(p_auto), &car));
    CHECK_EQ(car.climAutoRecirc, 1);
    const uint8_t p_sw[] = {0x40, 1, 1, 3, 1};
    CHECK(DecodeCarStatus(p_sw, sizeof(p_sw), &car));
    CHECK_EQ(car.climSwHeater[0], 1);
    CHECK_EQ(car.climSwHeaterAuto, 1);
    CHECK_EQ(car.climSwHeaterLevel, 3);
    CHECK_EQ(car.climSwHeaterSync, 1);
    const uint8_t p_tl[] = {0x3b, 0x00, 0xdc, 0};
    CHECK(DecodeCarStatus(p_tl, sizeof(p_tl), &car));
    CHECK_EQ(car.climTempLeft[0], 0x00);
    CHECK_EQ(car.climTempLeft[1], 0xdc);
    const uint8_t p_dur[] = {0x4e, 30, 10};
    CHECK(DecodeCarStatus(p_dur, sizeof(p_dur), &car));
    CHECK_EQ(car.climParkDuration, 30);
    CHECK_EQ(car.climParkDurStep, 10);
    const uint8_t p_seat[] = {0x4f, 3};
    CHECK(DecodeCarStatus(p_seat, sizeof(p_seat), &car));
    CHECK_EQ(car.climSeatFL, 3);
    const uint8_t p_pure[] = {0x76, 5, 1};
    CHECK(DecodeCarStatus(p_pure, sizeof(p_pure), &car));
    CHECK_EQ(car.climPureAirActive, 5);
    CHECK(car.climPureAirProgress);
    const uint8_t p_cfg[] = {0x61, 1, 0, 0, 1};
    CHECK(DecodeCarStatus(p_cfg, sizeof(p_cfg), &car));
    CHECK(car.climCfgFlags[0]);
    CHECK(!car.climCfgFlags[1]);
    CHECK(car.climCfgFlags[2]);

    // UpdateClimateFunctionList (0x000b6db8)
    CarAdaptation adapt;
    memset(&adapt, 0, sizeof(adapt));
    adapt.flags[8] = 7;
    adapt.flags[9] = 7;
    car.fsg[0x30].status = 2;
    car.fsg[0x79].status = 2;
    car.fsg[0x80].status = 2;
    car.fsg[0x7a].status = 2;
    car.fsg[0x51].status = 2;
    car.fsg[0x02].status = 2;
    car.fsg[0x3c].status = 2;
    car.fsg[0x3a].status = 2;
    car.fsg[0x39].status = 2;
    car.fsg[0x37].status = 2;
    UpdateClimateFunctionList(&car, adapt, true);
    CHECK_EQ(car.climFuncMaster, 2u);
    CHECK_EQ(car.climFuncPureAir, 2u);
    CHECK_EQ(car.climFuncSync, 2u);
    CHECK_EQ(car.climFuncRearLock, 2u);
    CHECK_EQ(car.climFuncRearTemp, 2u);
    CHECK_EQ(car.climFuncSetup, 2u);
    CHECK_EQ(car.climFuncWinHeater, 2u);
    CHECK_EQ(car.climFuncSwHeater, 2u);
    CHECK(car.climSeatFunc[0]);
    CHECK(!car.climSeatFunc[1]);
    CHECK(car.climSeatFunc[2]);

    // ComputeClimateDisplayMode (0x000b7710)
    CHECK_EQ(ComputeClimateDisplayMode(3, 0, 1, false, false), 1u);
    CHECK_EQ(ComputeClimateDisplayMode(3, 0, 1, false, true), 2u);
    CHECK_EQ(ComputeClimateDisplayMode(7, 0, 1, true, false), 3u);
    CHECK_EQ(ComputeClimateDisplayMode(7, 0, 1, false, false), 4u);

    // Timer decode & next-date computation (0x000b7970 / 0x000b7bfc)
    CarStatus::ClimTimer t;
    memset(&t, 0, sizeof(t));
    // 2026-12-24 is Thursday (weekday 4). Asking for Friday (5) 07:30 -> 2026-12-25.
    ComputeClimateTimerNextDate(30, 7, 5, 2026, 12, 24, 10, 0, &t);
    CHECK_EQ(t.day, 25);
    CHECK_EQ(t.month, 12);
    CHECK_EQ(t.hour, 7);
    CHECK_EQ(t.minute, 30);
    // Same weekday (Thursday = 4) earlier than now -> rolls +7 days to Dec 31.
    ComputeClimateTimerNextDate(0, 6, 4, 2026, 12, 24, 10, 0, &t);
    CHECK_EQ(t.day, 31);
    CHECK_EQ(t.month, 12);
    // Same weekday later than now -> stays today (Dec 24).
    ComputeClimateTimerNextDate(30, 18, 4, 2026, 12, 24, 10, 0, &t);
    CHECK_EQ(t.day, 24);
    // Out-of-range weekday clamps to Monday (1) -> Dec 28.
    ComputeClimateTimerNextDate(0, 8, 8, 2026, 12, 24, 10, 0, &t);
    CHECK_EQ(t.weekday, 1);
    CHECK_EQ(t.day, 28);
    // Mode 0 raw decode (BE year 2026 = 0x07ea, Dec 24 = Thursday = weekday 4).
    const uint8_t raw[6] = {15, 8, 24, 12, 0x07, 0xea};
    DecodeClimateTimerMode0(raw, 2026, 12, 24, 7, 0, &t);
    CHECK_EQ(t.hour, 8);
    CHECK_EQ(t.minute, 15);
    CHECK_EQ(t.weekday, 4);
    CHECK_EQ(t.day, 24);
}

static void test_ops_pdc_decoders_and_layout() {
    CarStatus st;
    memset(&st, 0, sizeof(st));
    memset(st.opsDist, 0xff, sizeof(st.opsDist));
    memset(st.opsStat, 0xff, sizeof(st.opsStat));

    // Mute (0x00), trailer (0x09), PDC auto activate (0xa0), setup/OPS maneuver (0xa6, 0xa7).
    const uint8_t m_mute[2] = {0x00, 1};
    CHECK(DecodeCarStatus(m_mute, 2, &st));
    CHECK(st.opsMute);
    const uint8_t m_trailer[2] = {0x09, 1};
    CHECK(DecodeCarStatus(m_trailer, 2, &st));
    CHECK(st.opsTrailer);
    const uint8_t m_auto[2] = {0xa0, 1};
    CHECK(DecodeCarStatus(m_auto, 2, &st));
    CHECK(st.pdcAutoActivate);
    const uint8_t m_sman[2] = {0xa6, 1};
    CHECK(DecodeCarStatus(m_sman, 2, &st));
    CHECK(st.pdcSetupManeuver);
    const uint8_t m_man[2] = {0xa7, 1};
    CHECK(DecodeCarStatus(m_man, 2, &st));
    CHECK(st.opsManeuver);

    // Front/rear distances are reversed into [3,2,1,0] and [7,6,5,4]; side right/left stay in order.
    const uint8_t d_front[5] = {0x01, 10, 20, 30, 40};
    const uint8_t d_right[5] = {0x02, 11, 22, 33, 44};
    const uint8_t d_rear[5]  = {0x03, 50, 60, 70, 80};
    const uint8_t d_left[5]  = {0x04, 55, 66, 77, 88};
    CHECK(DecodeCarStatus(d_front, 5, &st));
    CHECK(DecodeCarStatus(d_right, 5, &st));
    CHECK(DecodeCarStatus(d_rear, 5, &st));
    CHECK(DecodeCarStatus(d_left, 5, &st));
    CHECK_EQ(st.opsDist[3], 10); CHECK_EQ(st.opsDist[2], 20); CHECK_EQ(st.opsDist[1], 30); CHECK_EQ(st.opsDist[0], 40);
    CHECK_EQ(st.opsDist[8], 11); CHECK_EQ(st.opsDist[9], 22); CHECK_EQ(st.opsDist[10], 33); CHECK_EQ(st.opsDist[11], 44);
    CHECK_EQ(st.opsDist[7], 50); CHECK_EQ(st.opsDist[6], 60); CHECK_EQ(st.opsDist[5], 70); CHECK_EQ(st.opsDist[4], 80);
    CHECK_EQ(st.opsDist[12], 55); CHECK_EQ(st.opsDist[13], 66); CHECK_EQ(st.opsDist[14], 77); CHECK_EQ(st.opsDist[15], 88);

    // Sensor status (0x05..0x08) follows the same reversal for front/rear.
    const uint8_t s_front[5] = {0x05, 0x0f, 0x0d, 0x01, 0x0e};
    const uint8_t s_rear[5]  = {0x07, 0x02, 0x03, 0x04, 0x05};
    CHECK(DecodeCarStatus(s_front, 5, &st));
    CHECK(DecodeCarStatus(s_rear, 5, &st));
    CHECK_EQ(st.opsStat[3], 0x0f); CHECK_EQ(st.opsStat[2], 0x0d); CHECK_EQ(st.opsStat[1], 0x01); CHECK_EQ(st.opsStat[0], 0x0e);
    CHECK_EQ(st.opsStat[7], 0x02); CHECK_EQ(st.opsStat[6], 0x03); CHECK_EQ(st.opsStat[5], 0x04); CHECK_EQ(st.opsStat[4], 0x05);

    // PDC front/rear tone & volume (0x42, 0x43): data[1]=freq, data[2]=vol (0x000b9970).
    const uint8_t pdc_f[3] = {0x42, 5, 7};
    const uint8_t pdc_r[3] = {0x43, 3, 9};
    CHECK(DecodeCarStatus(pdc_f, 3, &st));
    CHECK(DecodeCarStatus(pdc_r, 3, &st));
    CHECK_EQ(st.pdcFrontFreq, 5); CHECK_EQ(st.pdcFrontVol, 7);
    CHECK_EQ(st.pdcRearFreq, 3); CHECK_EQ(st.pdcRearVol, 9);

    // Sensor layout (0x0c): 00 00 00 00 -> 4K(0), 04 04 00 00 -> 8K(1), 04 04 04 04 -> 360(2), malformed -> 4K(0).
    const uint8_t cnt_4k[5]  = {0x0c, 0, 0, 0, 0};
    const uint8_t cnt_8k[5]  = {0x0c, 4, 4, 0, 0};
    const uint8_t cnt_360[5] = {0x0c, 4, 4, 4, 4};
    const uint8_t cnt_bad[5] = {0x0c, 5, 0, 0xff, 0};
    CHECK(DecodeCarStatus(cnt_4k, 5, &st));
    CHECK_EQ(GetOpsSensorLayout(st), 0);
    CHECK(DecodeCarStatus(cnt_8k, 5, &st));
    CHECK_EQ(GetOpsSensorLayout(st), 1);
    CHECK(DecodeCarStatus(cnt_360, 5, &st));
    CHECK_EQ(GetOpsSensorLayout(st), 2);
    CHECK(DecodeCarStatus(cnt_bad, 5, &st));
    CHECK_EQ(GetOpsSensorLayout(st), 0);

    // IsOpsAvailable (0x000afbe4): platform 1 (PQ) is unconditionally available;
    // platform 2 (MQB) requires adapt[2] bit0, ignition (or bit1), and FSG 0x22..0x2b == 2.
    CarAdaptation adapt;
    memset(&adapt, 0, sizeof(adapt));
    CHECK(IsOpsAvailable(1, st, adapt, false));
    CHECK(!IsOpsAvailable(2, st, adapt, true));
    adapt.flags[2] = 1;
    CHECK(!IsOpsAvailable(2, st, adapt, true));
    st.fsg[0x22].status = 2;
    CHECK(IsOpsAvailable(2, st, adapt, true));
    CHECK(!IsOpsAvailable(2, st, adapt, false));
    adapt.flags[2] = 3;
    CHECK(IsOpsAvailable(2, st, adapt, false));
}

static void test_popup_stack_arbitration() {
    // Verify 0x00967a68 metadata column accessors.
    CHECK_EQ(PopPagePriority(0x64), 20u);
    CHECK_EQ(PopPagePriority(0x5f), 100u);
    CHECK_EQ(PopPagePriority(0x78), 99u);
    CHECK_EQ(PopPagePriority(0x8d), 100u);
    CHECK_EQ(PopPagePriority(0x6d), 40u);
    CHECK_EQ(PopPagePriority(0x70), 25u);
    CHECK_EQ(PopPagePriority(0xa8), 26u);
    CHECK_EQ(PopPagePriority(0xb4), 0xffu);
    CHECK(PopPageAllowNotReady(0x64));
    CHECK(PopPageAllowNotReady(0x5f));
    CHECK(!PopPageAllowNotReady(0x78));
    CHECK(PopPageDismissOnHigher(0x5f));
    CHECK(!PopPageDismissOnHigher(0x78));
    CHECK(PopPageWakeOnStandby(0x64));
    CHECK(PopPageWakeOnStandby(0x6d));
    CHECK(PopPageWakeOnStandby(0x8d));
    CHECK(!PopPageWakeOnStandby(0x78));

    // Higher-priority popup (0x64 prio 20) dismisses lower-priority dismiss=1 (0x5f prio 100).
    PopStack st;
    PopStackInit(&st);
    CHECK_EQ(PopStackTop(st), 0xb4u);
    PopArbitrateResult r = PopStackArbitrateShow(&st, 0x5f);
    CHECK(r.inserted);
    CHECK_EQ(r.dismiss_pop_id, -1);
    CHECK_EQ(r.hide_pop_id, -1);
    CHECK_EQ(PopStackTop(st), 0x5fu);

    r = PopStackArbitrateShow(&st, 0x64);
    CHECK(r.inserted);
    CHECK_EQ(r.dismiss_pop_id, 0x5f);
    CHECK_EQ(r.hide_pop_id, -1);
    CHECK_EQ(PopStackClose(&st, 0x5f), -1);
    CHECK_EQ(PopStackTop(st), 0x64u);
    CHECK_EQ(PopStackClose(&st, 0x64), -1);
    CHECK_EQ(PopStackTop(st), 0xb4u);

    // Higher-priority popup (0x64 prio 20) over lower-priority dismiss=0 (0x78 prio 99):
    // stock 0x00053454 leaves 0x78 in state 1 on its lower IGDT layer while 0x64 is on top;
    // when 0x64 closes, 0x78 is already active and becomes top again.
    PopStackInit(&st);
    PopStackArbitrateShow(&st, 0x78);
    CHECK_EQ(PopStackTop(st), 0x78u);
    r = PopStackArbitrateShow(&st, 0x64);
    CHECK(r.inserted);
    CHECK_EQ(r.dismiss_pop_id, -1);
    CHECK_EQ(r.hide_pop_id, -1);
    CHECK_EQ(st.counts[0], 2);
    CHECK_EQ(st.counts[3], 0);
    CHECK_EQ(PopStackTop(st), 0x64u);
    int32_t restored = PopStackClose(&st, 0x64);
    CHECK_EQ(restored, -1);
    CHECK_EQ(PopStackTop(st), 0x78u);
    CHECK_EQ(st.counts[0], 1);

    // Equal-priority replacement: dismiss=1 (0x5f prio 100) -> dismissed; dismiss=0 (0x00 prio 100) -> hidden.
    PopStackInit(&st);
    PopStackArbitrateShow(&st, 0x5f);
    r = PopStackArbitrateShow(&st, 0x16);
    CHECK_EQ(r.dismiss_pop_id, 0x5f);
    CHECK_EQ(r.hide_pop_id, -1);
    PopStackClose(&st, 0x5f);
    PopStackClose(&st, 0x16);

    PopStackInit(&st);
    PopStackArbitrateShow(&st, 0x00);
    r = PopStackArbitrateShow(&st, 0x16);
    CHECK_EQ(r.dismiss_pop_id, -1);
    CHECK_EQ(r.hide_pop_id, 0x00);
    CHECK_EQ(st.counts[3], 1);
    CHECK_EQ(PopStackState(st, 0x00), 4);
    CHECK_EQ(PopStackState(st, 0x16), 1);
    CHECK_EQ(PopStackClose(&st, 0x16), 0x00);
    CHECK_EQ(PopStackTop(st), 0x00u);

    // Equal-priority dismissal chain (0x00 hidden -> 0x5f shown -> 0x16 dismisses 0x5f):
    // closing dismissed 0x5f must NOT prematurely restore hidden 0x00 on top of 0x16;
    // 0x00 stays hidden until 0x16 closes.
    PopStackInit(&st);
    PopStackArbitrateShow(&st, 0x00);  // prio 100, dismiss=0 -> state 1
    r = PopStackArbitrateShow(&st, 0x5f);  // prio 100, dismiss=1 -> hides 0x00 in state 4
    CHECK_EQ(r.hide_pop_id, 0x00);
    CHECK_EQ(r.dismiss_pop_id, -1);
    r = PopStackArbitrateShow(&st, 0x16);  // prio 100 -> dismisses 0x5f (moved to state 4)
    CHECK_EQ(r.dismiss_pop_id, 0x5f);
    CHECK_EQ(r.hide_pop_id, -1);
    CHECK_EQ(PopStackState(st, 0x5f), 4);
    CHECK_EQ(PopStackState(st, 0x16), 1);
    CHECK_EQ(PopStackClose(&st, 0x5f), -1);  // must NOT restore 0x00 while 0x16 is shown
    CHECK_EQ(st.counts[0], 1);
    CHECK_EQ(st.counts[3], 1);
    CHECK_EQ(PopStackState(st, 0x00), 4);
    CHECK_EQ(PopStackTop(st), 0x16u);
    CHECK_EQ(PopStackClose(&st, 0x16), 0x00);  // now 0x00 restores
    CHECK_EQ(PopStackTop(st), 0x00u);
    CHECK_EQ(st.counts[3], 0);

    // Seat-heater 0x8d over prio 100 dismiss=1 (0x5f): dismisses 0x5f.
    PopStackInit(&st);
    PopStackArbitrateShow(&st, 0x5f);
    r = PopStackArbitrateShow(&st, 0x8d);
    CHECK_EQ(r.dismiss_pop_id, 0x5f);
    CHECK_EQ(r.hide_pop_id, -1);

    // 10-slot capacity saturation: fill 10 distinct dismiss=0 popups; 11th does not overflow.
    PopStackInit(&st);
    const uint32_t ids[10] = {0x00, 0x01, 0x02, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x11};
    for (int i = 0; i < 10; ++i) {
        r = PopStackArbitrateShow(&st, ids[i]);
        CHECK(r.inserted);
    }
    CHECK_EQ(st.counts[0] + st.counts[3], 10);
    r = PopStackArbitrateShow(&st, 0x78);
    CHECK(!r.inserted);
    CHECK_EQ(st.counts[0] + st.counts[3], 10);
}

static void test_popup_timers_and_hold() {
    // Hold: PopTimerStart adds +1000 ms to non-zero hold; ClosePage during hold sets pending=1.
    PopTimerSlot slot;
    PopTimerStart(0x5f, &slot);
    CHECK_EQ(slot.auto_ms, 0u);
    CHECK_EQ(slot.hold_ms, 3000u);
    CHECK_EQ(slot.pending, 0u);
    slot.pending = 1;
    CHECK(!PopTimerTick(0x5f, &slot));
    CHECK_EQ(slot.hold_ms, 2000u);
    CHECK(!PopTimerTick(0x5f, &slot));
    CHECK_EQ(slot.hold_ms, 1000u);
    CHECK(PopTimerTick(0x5f, &slot));
    CHECK_EQ(slot.hold_ms, 0u);

    // Auto-close: 0x16 has auto_ms=2000, hold_ms=0.
    PopTimerStart(0x16, &slot);
    CHECK_EQ(slot.auto_ms, 2000u);
    CHECK_EQ(slot.hold_ms, 0u);
    bool bl_off = false;
    CHECK(!PopTimerTick(0x16, &slot, &bl_off));
    CHECK(!bl_off);
    CHECK(!PopTimerTick(0x16, &slot, &bl_off));
    CHECK(!bl_off);
    CHECK(PopTimerTick(0x16, &slot, &bl_off));
    CHECK(!bl_off);

    // Popup 0x6d (temp protect): auto_ms=10000, hold_ms=2000 -> signals backlight off (0x00056a00).
    PopTimerStart(0x6d, &slot);
    CHECK_EQ(slot.auto_ms, 10000u);
    CHECK_EQ(slot.hold_ms, 3000u);
    bl_off = false;
    for (int i = 0; i < 10; ++i) {
        CHECK(!PopTimerTick(0x6d, &slot, &bl_off));
        CHECK(!bl_off);
    }
    CHECK(PopTimerTick(0x6d, &slot, &bl_off));
    CHECK(bl_off);
    CHECK_EQ(slot.hold_ms, 0u);
}

static void test_popup_standby_wake_and_redim() {
    PopCheckShowInput in;
    in.cur_display_page = 1;
    in.power_state = 7;  // standby
    in.hmi_run = 0;
    in.hmi_ready = 0;
    in.region_mode = 1;

    // Standby: non-wake rejected, wake allowed.
    in.pop_id = 0x16;
    CHECK(!PopCheckShow(in));
    in.pop_id = 0x78;
    CHECK(!PopCheckShow(in));
    in.pop_id = 0x64;
    CHECK(PopCheckShow(in));
    in.pop_id = 0x0b;
    CHECK(PopCheckShow(in));

    // RUN mode but HMI not ready (+0x15 == 0): non-wake rejected except region-2 SafeCode 0xa8 / 0x70.
    in.power_state = 3;
    in.hmi_run = 1;
    in.hmi_ready = 0;
    in.pop_id = 0x16;
    CHECK(!PopCheckShow(in));
    in.pop_id = 0x64;
    CHECK(PopCheckShow(in));

    bool set_ready = false;
    in.region_mode = 1;
    in.pop_id = 0xa8;
    CHECK(!PopCheckShow(in, &set_ready));
    CHECK(!set_ready);

    in.region_mode = 2;
    in.pop_id = 0xa8;
    CHECK(PopCheckShow(in, &set_ready));
    CHECK(set_ready);

    set_ready = false;
    in.pop_id = 0x70;
    CHECK(PopCheckShow(in, &set_ready));
    CHECK(!set_ready);

    // Re-dim tracking: PopStackHasActiveWake is true while a wake popup is shown or hidden, false after close.
    PopStack st;
    PopStackInit(&st);
    CHECK(!PopStackHasActiveWake(st));
    PopStackArbitrateShow(&st, 0x78);  // non-wake
    CHECK(!PopStackHasActiveWake(st));
    PopStackArbitrateShow(&st, 0x64);  // wake=1
    CHECK(PopStackHasActiveWake(st));
    PopStackClose(&st, 0x64);
    CHECK(!PopStackHasActiveWake(st));
}

static void test_system_popup_triggers() {
    // All 9 system popup screens must be registered in ScreenHasPhase2Page.
    const uint8_t screens[] = {0x7e, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0xbe, 0xbf};
    for (unsigned i = 0; i < sizeof(screens); ++i) {
        CHECK(ScreenHasPhase2Page(screens[i]));
    }

    // BEM battery low / shutdown warnings (VBAPProxy 0x000b7130 / 0x000b71f4).
    BatteryWarningState b = {0, 0, 0};
    // PQ (platform 1), RUN (3), ignition off (0), warn1=1 -> shows 0x6b (confirm battery low).
    BatteryWarningAction ba = EvaluateBatteryLowWarning(&b, 3, 1, 0, 1, 0, false, false, false);
    CHECK(ba.show_6b && !ba.show_64 && !ba.close_6b && !ba.close_64);
    CHECK_EQ(b.warn1, 1);
    CHECK_EQ(b.warn2, 0);
    // Escalate to warn2=1 -> shows 0x64 (shutdown alert) and closes 0x6b.
    ba = EvaluateBatteryLowWarning(&b, 3, 1, 0, 1, 1, false, true, false);
    CHECK(ba.show_64 && ba.close_6b && !ba.show_6b && !ba.close_64);
    CHECK_EQ(b.warn2, 1);
    // Drop warn2 back to 0 while warn1=1 -> closes 0x64 and re-shows 0x6b.
    ba = EvaluateBatteryLowWarning(&b, 3, 1, 0, 1, 0, false, false, true);
    CHECK(ba.close_64 && ba.show_6b && !ba.show_64);
    // PQ ignition turns on (1) while warn1=1 -> closes 0x6b.
    ba = EvaluateBatteryLowWarning(&b, 3, 1, 1, 1, 0, false, true, false);
    CHECK(ba.close_6b && !ba.show_6b);
    // MQB (platform 2) shows even with ignition on (1).
    b.warn1 = 0; b.warn2 = 0; b.last_ign = 1;
    ba = EvaluateBatteryLowWarning(&b, 3, 2, 1, 0, 1, false, false, false);
    CHECK(ba.show_64 && ba.close_6b);
    // Power state OFF (8) resets warn flags and closes active battery screens.
    ba = EvaluateBatteryLowWarning(&b, 8, 2, 1, 1, 1, false, true, true);
    CHECK(ba.close_6b && ba.close_64 && !ba.show_6b && !ba.show_64);
    CHECK_EQ(b.warn1, 0);
    CHECK_EQ(b.warn2, 0);

    // VIP thermal warnings (VPowerProxy 0x0005bab4 sub 7: 0x69 high, 0x6a low, 0x6d display).
    uint8_t prev_temp = 2;
    uint8_t temp_prot = 0;
    // High temp (state 3) from normal (2) -> shows 0x69.
    VipTempAction ta = EvaluateVipTemperature(&prev_temp, &temp_prot, 40, 3, false, false);
    CHECK(ta.show_69 && !ta.show_6a && !ta.show_6d && ta.reset_media_temp_ui);
    CHECK_EQ(prev_temp, 3);
    // Return to normal (state 2) with normal display temp -> closes 0x69.
    ta = EvaluateVipTemperature(&prev_temp, &temp_prot, 40, 2, true, false);
    CHECK(ta.close_69 && !ta.show_6d && temp_prot == 0);
    // Low temp (state 0) from normal (2) -> shows 0x6a.
    ta = EvaluateVipTemperature(&prev_temp, &temp_prot, 0, 0, false, false);
    CHECK(ta.show_6a && !ta.show_69 && ta.reset_media_temp_ui);
    // Return to normal (state 2) with hot display (>= 82 C) -> closes 0x6a, shows 0x6d, sets temp_protect.
    ta = EvaluateVipTemperature(&prev_temp, &temp_prot, 85, 2, false, true);
    CHECK(ta.close_6a && ta.show_6d && temp_prot == 1 && ta.reset_media_temp_ui);
    // Display cools into [-31, 66] -> clears temp_protect, closes 0x6d, restores backlight.
    ta = EvaluateVipTemperature(&prev_temp, &temp_prot, 60, 2, false, false);
    CHECK(ta.close_6d && ta.restore_backlight_check && temp_prot == 0);
    // Freezing display (<= -37 C) -> turns off backlight and sets temp_protect without showing 0x6d.
    ta = EvaluateVipTemperature(&prev_temp, &temp_prot, -40, 2, false, false);
    CHECK(ta.turn_off_backlight && !ta.show_6d && temp_prot == 1);

    // OPS error popup 0x66 (VBAPProxy::showOpsErrorPOP 0x000b8180).
    CHECK(ShouldShowOpsErrorPopup(0x25, 1, 1, 1));
    CHECK(ShouldShowOpsErrorPopup(0x28, 1, 5, 1));
    CHECK(!ShouldShowOpsErrorPopup(0x24, 1, 1, 1));
    CHECK(!ShouldShowOpsErrorPopup(0x29, 1, 1, 1));
    CHECK(!ShouldShowOpsErrorPopup(0x25, 2, 1, 1));
    CHECK(!ShouldShowOpsErrorPopup(0x25, 1, 2, 1));
    CHECK(!ShouldShowOpsErrorPopup(0x25, 1, 1, 0));

    // Climate error popup 0x65 (VBAPProxy::showClimateErrorPOP 0x000b80f4).
    CHECK(ShouldShowClimateErrorPopup(2, 0x35, 1, 1, 1));
    CHECK(ShouldShowClimateErrorPopup(2, 0x35, 1, 5, 1));
    CHECK(!ShouldShowClimateErrorPopup(1, 0x35, 1, 1, 1));
    CHECK(!ShouldShowClimateErrorPopup(2, 0x34, 1, 1, 1));
    CHECK(!ShouldShowClimateErrorPopup(2, 0x35, 0, 1, 1));
    CHECK(!ShouldShowClimateErrorPopup(2, 0x35, 1, 2, 1));
    CHECK(!ShouldShowClimateErrorPopup(2, 0x35, 1, 1, 0));
}

static void test_safecode_lock_gate() {
    // All 4 SafeCode screens must be registered in ScreenHasPhase2Page.
    CHECK(ScreenHasPhase2Page(0xe8));
    CHECK(ScreenHasPhase2Page(0xd9));
    CHECK(ScreenHasPhase2Page(0xda));
    CHECK(ScreenHasPhase2Page(0xdb));

    // While locked (1) in region mode 2, only SafeCode popups (0x6f, 0x70, 0x71, 0xa8) are allowed.
    CHECK(SafeCodeAllowsPopup(1, 2, 0x6f));
    CHECK(SafeCodeAllowsPopup(1, 2, 0x70));
    CHECK(SafeCodeAllowsPopup(1, 2, 0x71));
    CHECK(SafeCodeAllowsPopup(1, 2, 0xa8));
    CHECK(!SafeCodeAllowsPopup(1, 2, 0x66));
    CHECK(!SafeCodeAllowsPopup(1, 2, 0x69));
    CHECK(!SafeCodeAllowsPopup(1, 2, 0x6b));
    CHECK(!SafeCodeAllowsPopup(1, 2, 0x64));
    CHECK(!SafeCodeAllowsPopup(1, 2, 0x16));
    CHECK(SafeCodeAllowsPopup(0, 2, 0x66));
    CHECK(SafeCodeAllowsPopup(1, 1, 0x66));

    // PSS block 0x58 password decode (0x001c5a90).
    char pin[5] = {};
    const uint8_t pss_pw[12] = {0x58, 0, 0, 0, 0, 0, 5, 0, 1, 2, 3, 4};
    CHECK(DecodeSafeCodePasswordPss(pss_pw, sizeof(pss_pw), pin));
    CHECK_EQ(pin[0], '1');
    CHECK_EQ(pin[1], '2');
    CHECK_EQ(pin[2], '3');
    CHECK_EQ(pin[3], '4');
    CHECK_EQ(pin[4], '\0');
    const uint8_t pss_pw_bad[12] = {0x58, 1, 0, 0, 0, 0, 5, 0, 1, 2, 3, 4};
    CHECK(!DecodeSafeCodePasswordPss(pss_pw_bad, sizeof(pss_pw_bad), pin));
    CHECK(!DecodeSafeCodePasswordPss(pss_pw, 11, pin));

    // Exact VMF TX frames for SafeCode remaining attempts, assembly unlock, shutdown, hour mode.
    uint8_t rem_msg[12] = {};
    BuildSafeCodeRemainingAttemptWrite(1, rem_msg);
    const uint8_t expect_rem[12] = {0x8c, 1, 0, 8, 0x72, 0x59, 0, 0, 0, 0, 1, 1};
    for (int i = 0; i < 12; ++i) CHECK_EQ(rem_msg[i], expect_rem[i]);

    uint8_t asm_msg[13] = {};
    BuildSafeCodeAssemblyUnlockWrite(1, 49, asm_msg);
    const uint8_t expect_asm[13] = {0x8c, 1, 0, 9, 0x72, 0x5c, 0, 0, 0, 0, 2, 1, 49};
    for (int i = 0; i < 13; ++i) CHECK_EQ(asm_msg[i], expect_asm[i]);

    uint8_t shut_msg[6] = {};
    BuildSafeCodeShutdownRadioMsg(shut_msg);
    const uint8_t expect_shut[6] = {0x8f, 0x2e, 0, 2, 4, 0};
    for (int i = 0; i < 6; ++i) CHECK_EQ(shut_msg[i], expect_shut[i]);

    uint8_t hr_msg[6] = {};
    BuildSafeCodeDisableHourModeMsg(true, hr_msg);
    CHECK_EQ(hr_msg[4], 4);
    CHECK_EQ(hr_msg[5], 1);
    BuildSafeCodeDisableHourModeMsg(false, hr_msg);
    CHECK_EQ(hr_msg[4], 4);
    CHECK_EQ(hr_msg[5], 2);

    // PIN submission state transitions (0x0037d034).
    uint8_t attempts = 2;
    CHECK_EQ(EvaluateSafeCodePinSubmit("9999", "1234", &attempts), kSafeCodePinWrong);
    CHECK_EQ(attempts, 1);
    CHECK_EQ(EvaluateSafeCodePinSubmit("9999", "1234", &attempts), kSafeCodePinWrongLock);
    CHECK_EQ(attempts, 0);
    attempts = 2;
    CHECK_EQ(EvaluateSafeCodePinSubmit("1234", "1234", &attempts), kSafeCodePinMatch);
    CHECK_EQ(attempts, 2);

    // Assembly-line key unlock transitions (VPowerProxy 0x0005bab4 0x74:0x01 0x83).
    uint8_t key_flag = 1, asm_en = 1, asm_cnt = 1;
    SafeCodeAssemblyAction act = EvaluateSafeCodeAssemblyUnlock(0x55, &key_flag, &asm_en, &asm_cnt);
    CHECK(!act.unlock && key_flag == 1 && asm_cnt == 1);
    act = EvaluateSafeCodeAssemblyUnlock(0x54, &key_flag, &asm_en, &asm_cnt);
    CHECK(act.unlock && act.sync_pss && key_flag == 0 && asm_cnt == 0 && asm_en == 0);
    // Once disabled/exhausted, next key is rejected.
    key_flag = 1;
    act = EvaluateSafeCodeAssemblyUnlock(0x94, &key_flag, &asm_en, &asm_cnt);
    CHECK(!act.unlock && key_flag == 0);
    // Mode 2 (unlimited factory mode) unlocks without PSS sync.
    key_flag = 1; asm_en = 2; asm_cnt = 0;
    act = EvaluateSafeCodeAssemblyUnlock(0xd4, &key_flag, &asm_en, &asm_cnt);
    CHECK(act.unlock && !act.sync_pss && key_flag == 0);
}

static void test_car_fpa_tpms_popups() {
    // All 11 Car / FPA / TPMS / Climate / Personalization popup screens must be registered.
    const uint8_t screens[] = {0x74, 0x9f, 0xa0, 0xa2, 0xa4, 0xa6, 0xb4, 0xb6, 0xc4, 0xd5, 0xd6};
    for (unsigned i = 0; i < sizeof(screens); ++i) {
        CHECK(ScreenHasPhase2Page(screens[i]));
    }

    // Selector 0x44 (TPMS calc result) and 0x60 (FPA available profiles) decoding.
    CarStatus car = {};
    const uint8_t tpms44[2] = {0x44, 2};
    CHECK(!DecodeCarStatus(tpms44, 1, &car));
    CHECK(DecodeCarStatus(tpms44, 2, &car));
    CHECK_EQ(car.tpmsCalcResult, 2);

    // 0x60: [1]=comfort, [2]=normal, [3]=sport, [4]=offroad, [5]=eco, [6]=race, [7]=individual.
    const uint8_t fpa60[8] = {0x60, 1, 1, 1, 0, 1, 0, 1};
    CHECK(!DecodeCarStatus(fpa60, 7, &car));
    CHECK(DecodeCarStatus(fpa60, 8, &car));
    CHECK(car.fpaProfiles[0]);   // comfort (+0x524)
    CHECK(car.fpaProfiles[1]);   // normal (+0x525)
    CHECK(car.fpaProfiles[2]);   // sport (+0x526)
    CHECK(car.fpaProfiles[3]);   // eco (+0x527)
    CHECK(!car.fpaProfiles[4]);  // race (+0x528)
    CHECK(!car.fpaProfiles[5]);  // offroad (+0x529)
    CHECK(car.fpaProfiles[6]);   // individual (+0x52a)

    // IsFpaAvailable (0x000afcc0): adapt[0x11] bits 0..3 + ign + speed + drivingLock + fsg[1]==2.
    CarAdaptation adapt = {};
    car.fsg[1].status = 2;
    CHECK(!IsFpaAvailable(car, adapt, true));
    adapt.flags[0x11] = 0x01;  // bit 0 enabled
    CHECK(IsFpaAvailable(car, adapt, true));
    CHECK(!IsFpaAvailable(car, adapt, false));  // bit 1 = 0 requires ignition
    adapt.flags[0x11] = 0x03;  // bit 0 + bit 1
    CHECK(IsFpaAvailable(car, adapt, false));
    car.vehicleSpeed = 500;
    adapt.flags[0x11] = 0x09;  // bit 3 standstill lock
    CHECK(!IsFpaAvailable(car, adapt, true));
    car.vehicleSpeed = 0;
    car.speedDrivingLock = true;
    adapt.flags[0x11] = 0x01;  // bit 2 = 0 -> blocked by driving lock
    CHECK(!IsFpaAvailable(car, adapt, true));
    adapt.flags[0x11] = 0x05;  // bit 2 = 1 -> allowed while driving
    CHECK(IsFpaAvailable(car, adapt, true));
    car.fsg[1].status = 1;
    CHECK(!IsFpaAvailable(car, adapt, true));

    // Popup priority arbitration: OPS (0x0b, prio 29) preempts FPA (0x0a, prio 29).
    PopStack st;
    PopStackInit(&st);
    PopArbitrateResult r = PopStackArbitrateShow(&st, 0x0a);
    CHECK(r.inserted);
    CHECK_EQ(PopStackTop(st), 0x0au);
    r = PopStackArbitrateShow(&st, 0x0b);
    CHECK(r.inserted);
    CHECK_EQ(r.hide_pop_id, 0x0a);
    CHECK_EQ(PopStackTop(st), 0x0bu);

    // Timer table verification for TPMS calc result (0x94) and personalization operation (0xac).
    CHECK_EQ(PopPageAutoCloseMs(0x94), 5000u);
    CHECK_EQ(PopPageHoldMs(0x94), 2000u);
    CHECK_EQ(PopPageAutoCloseMs(0xac), 5000u);
    CHECK_EQ(PopPageHoldMs(0xac), 0u);
}

static void test_service_etm_diag_proxies() {
    // 1. VServiceProxy 0xBD / 0x8F / 0xC0 TX framing (stock 0x002016f4..0x002018f4 & sysupdate 0x18358).
    uint8_t msg5[5];
    BuildServiceSWDownloadModeMsg(1, msg5);
    const uint8_t exp_mode[5] = {0xbd, 0x05, 0x00, 0x01, 1};
    for (int i = 0; i < 5; ++i) CHECK_EQ(msg5[i], exp_mode[i]);

    BuildServiceSystemUpdateEntryMsg(0, msg5);
    const uint8_t exp_entry[5] = {0xbd, 0x06, 0x00, 0x01, 0};
    for (int i = 0; i < 5; ++i) CHECK_EQ(msg5[i], exp_entry[i]);

    BuildServiceReleasePackageMsg(2, msg5);
    const uint8_t exp_rel[5] = {0xbd, 0x07, 0x00, 0x01, 2};
    for (int i = 0; i < 5; ++i) CHECK_EQ(msg5[i], exp_rel[i]);

    uint8_t msg4[4];
    BuildServiceUpdateStartMsg(msg4);
    const uint8_t exp_start[4] = {0xbd, 0x08, 0x00, 0x00};
    for (int i = 0; i < 4; ++i) CHECK_EQ(msg4[i], exp_start[i]);

    BuildServiceUpdateExitMsg(msg4);
    const uint8_t exp_exit[4] = {0xbd, 0x09, 0x00, 0x00};
    for (int i = 0; i < 4; ++i) CHECK_EQ(msg4[i], exp_exit[i]);

    uint8_t msg6[6];
    BuildServiceRadioMonitorTypeMsg(2, msg6);
    const uint8_t exp_mon[6] = {0x8f, 0x22, 0x00, 0x02, 0x30, 2};
    for (int i = 0; i < 6; ++i) CHECK_EQ(msg6[i], exp_mon[i]);

    // Screenshot framing clamps path length to 250 bytes.
    uint8_t long_path[255];
    for (int i = 0; i < 255; ++i) long_path[i] = 'a';
    uint8_t shot[256];
    uint16_t shot_len = 0;
    CHECK(!BuildServiceScreenShotMsg(false, 0, 5, shot, &shot_len));
    CHECK(BuildServiceScreenShotMsg(true, long_path, 255, shot, &shot_len));
    CHECK_EQ(shot_len, 255u);
    CHECK_EQ(shot[0], 0xc0);
    CHECK_EQ(shot[1], 1);
    CHECK_EQ(shot[2], 0);
    CHECK_EQ(shot[3], 251);
    CHECK_EQ(shot[4], 250);

    // 2. VServiceProxy 0xBE RX parsing & bounds checks.
    ServiceRxEvent ev;
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x00, 0, 4, &ev));
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x00, exp_start, 0, &ev));
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x04, exp_start, 0, &ev));

    // Truncated 0xbe:0x01 (needs >= 2 bytes for selector + sub).
    const uint8_t trunc_01[1] = {3};
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x01, trunc_01, 1, &ev));

    // Progress > 100% is clamped to 100.
    const uint8_t prog_over[1] = {150};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x04, prog_over, 1, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlProgress);
    CHECK_EQ(ev.progress, 100);
    const uint8_t prog_ok[1] = {42};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x04, prog_ok, 1, &ev));
    CHECK_EQ(ev.progress, 42);

    // Empty package list (0xbe:0x01, data={1, 0}) and oversized version strings.
    const uint8_t empty_pkg[2] = {1, 0};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, empty_pkg, 2, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlReleasePkg1);
    CHECK_EQ(ev.text_len, 0);
    CHECK_EQ(ev.text[0], 0);

    uint8_t huge_info[80];
    huge_info[0] = 2;
    for (int i = 1; i < 80; ++i) huge_info[i] = 'V';
    CHECK(DecodeServiceVmfMsg(0xbe, 0x00, huge_info, 80, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlInfo2PushE4);
    CHECK_EQ(ev.text_len, 62);
    CHECK_EQ(ev.text[62], 0);

    uint8_t huge_detail[120];
    huge_detail[0] = 3;
    huge_detail[1] = 1;
    for (int i = 2; i < 120; ++i) huge_detail[i] = 'D';
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, huge_detail, 120, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlDetail);
    CHECK_EQ(ev.text_len, 99);
    CHECK_EQ(ev.text[99], 0);
    CHECK(ev.set_update_btn_flag);

    // 0xbe:0x01 data[0]==0 (exit push 0xe2, len >= 1) vs {3, 0} (abort push 0xe2, len >= 2).
    const uint8_t exit_e2[1] = {0};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, exit_e2, 1, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlExitPushE2);
    CHECK(!ev.set_update_btn_flag);

    const uint8_t exit_e2_2[2] = {0, 0};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, exit_e2_2, 2, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlExitPushE2);
    CHECK(!ev.set_update_btn_flag);

    const uint8_t abort_e2[2] = {3, 0};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, abort_e2, 2, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlAbortPushE2);
    CHECK(ev.set_update_btn_flag);

    const uint8_t beep_80[1] = {1};
    CHECK(DecodeServiceVmfMsg(0x80, 0x01, beep_80, 1, &ev));
    CHECK_EQ(ev.action, kServiceRxBeep);

    // 3. VDiagProxy 0xA1 / 0x73 decoders (display test, EOL, Ch 50 engineering mode, thresholds).
    uint8_t eng = 1;
    const uint8_t eng_off[1] = {0};
    CHECK(!DecodeDiagEngineeringMode(0xa1, 0x0a, eng_off, 0, &eng));
    CHECK(DecodeDiagEngineeringMode(0xa1, 0x0a, eng_off, 1, &eng));
    CHECK_EQ(eng, 0);
    const uint8_t eng_on[1] = {1};
    CHECK(DecodeDiagEngineeringMode(0xa1, 0x0a, eng_on, 1, &eng));
    CHECK_EQ(eng, 1);

    CHECK_EQ(DiagMapRegionFromBrand(0), 0);
    CHECK_EQ(DiagMapRegionFromBrand(1), 1);
    CHECK_EQ(DiagMapRegionFromBrand(2), 3);
    CHECK_EQ(DiagMapRegionFromBrand(3), 2);
    CHECK_EQ(DiagMapRegionFromBrand(4), 4);
    CHECK_EQ(DiagMapRegionFromBrand(5), 5);

    CHECK_EQ(DiagMapMlCountryCode(1, 0), 0);
    CHECK_EQ(DiagMapMlCountryCode(1, 9), 1);
    CHECK_EQ(DiagMapMlCountryCode(2, 2), 3);
    CHECK_EQ(DiagMapMlCountryCode(2, 3), 2);
    CHECK_EQ(DiagMapMlCountryCode(2, 4), 4);
    CHECK_EQ(DiagMapMlCountryCode(2, 9), 0);

    uint8_t lang_mask[5] = {};
    DecodeDiagMmiLangMask(0x15, lang_mask);
    CHECK_EQ(lang_mask[0], 1);
    CHECK_EQ(lang_mask[1], 0);
    CHECK_EQ(lang_mask[2], 0);
    CHECK_EQ(lang_mask[3], 1);
    CHECK_EQ(lang_mask[4], 1);

    DiagThresholdState th = {};
    const uint8_t th_bad[6] = {5, 10, 20, 10, 30, 15};
    CHECK(!DecodeDiagThresholds(th_bad, 5, &th));
    CHECK(DecodeDiagThresholds(th_bad, 6, &th));
    CHECK(th.invalid);
    const uint8_t th_ok[6] = {10, 5, 20, 10, 30, 15};
    CHECK(DecodeDiagThresholds(th_ok, 6, &th));
    CHECK(!th.invalid);
    CHECK_EQ(th.bt_limit, 30);

    DiagDisplayTestState dt = {};
    const uint8_t dt_start[5] = {0x73, 0x1a, 0x03, 0x02, 0x04};
    CHECK(!DecodeDiagDisplayTestCmd(dt_start, 3, true, &dt));
    CHECK(DecodeDiagDisplayTestCmd(dt_start, 5, true, &dt));
    CHECK_EQ(dt.status, 0xc0);
    CHECK_EQ(dt.color, 2);
    CHECK_EQ(dt.pattern, 4);
    CHECK(dt.show_screen_59);
    const uint8_t dt_stop[5] = {0x73, 0x1a, 0x00, 0x00, 0x00};
    CHECK(DecodeDiagDisplayTestCmd(dt_stop, 5, true, &dt));
    CHECK_EQ(dt.status, 0);
    CHECK(dt.close_screen_59);

    DiagEolState eol = {};
    eol.status = 0x0d;
    CHECK_EQ(StepDiagEolStatus(2, &eol), 9);
    CHECK_EQ(eol.status, 9);
    CHECK_EQ(StepDiagEolStatus(3, &eol), 9);
    CHECK_EQ(StepDiagEolStatus(4, &eol), 0x0b);
    CHECK_EQ(eol.status, 0x0d);

    // 4. ServiceDataState & EtmDataState round-trip state & bounds.
    ServiceDataState sd;
    ServiceDataInit(&sd);
    CHECK_EQ(sd.fm_am_input_rre, 1);
    CHECK_EQ(sd.release_number, 2);
    CHECK_EQ(sd.eng_frequency, 0x28c8);
    CHECK_EQ(sd.signal_quality, 50);
    CHECK_EQ(sd.field_strength, 35);
    ServiceDataSetProgress(&sd, 150);
    CHECK_EQ(sd.swdl_progress, 100);
    ServiceDataSetInfo(&sd, 0, huge_info + 1, 79);
    CHECK_EQ(sd.info_len[0], 62);
    CHECK_EQ(sd.info[0][62], 0);
    ServiceDataSetReleasePkg(&sd, 0, huge_detail + 2, 118);
    CHECK_EQ(sd.release_pkg_len[0], 100);
    CHECK_EQ(sd.release_pkg[0][100], 0);

    EtmDataState etm;
    EtmDataInit(&etm);
    CHECK_EQ(etm.radio_monitor_type, 2);
    CHECK_EQ(etm.adjust_value_type, 6);
    CHECK_EQ(etm.bt_inquiry_count, 0);
    EtmSettingData cfg;
    for (int i = 0; i < 0x1a; ++i) cfg.bytes[i] = static_cast<uint8_t>(i + 1);
    EtmDataSetSetting(&etm, &cfg);
    EtmSettingData cfg_out;
    EtmDataGetSetting(&etm, &cfg_out);
    CHECK_EQ(cfg_out.bytes[0], 1);
    CHECK_EQ(cfg_out.bytes[0x19], 0x1a);
    EtmBtInquiryEntry inq = {};
    inq.bytes[2] = 30;  // out of bounds (< 30)
    CHECK(!EtmDataSetBtInquiry(&etm, &inq));
    CHECK_EQ(etm.bt_inquiry_count, 0);
    inq.bytes[2] = 4;
    inq.bytes[10] = 0x5a;
    CHECK(EtmDataSetBtInquiry(&etm, &inq));
    CHECK_EQ(etm.bt_inquiry_count, 5);
    EtmBtInquiryEntry all_inq[30];
    CHECK_EQ(EtmDataGetBtInquiry(&etm, all_inq), 5);
    CHECK_EQ(all_inq[4].bytes[10], 0x5a);
    etm.bt_devices_selected_index = 3;
    etm.power_speller_type = 2;
    CHECK_EQ(etm.bt_devices_selected_index, 3u);
    CHECK_EQ(etm.power_speller_type, 2);
}

static void test_swdl_state_and_bounds() {
    // 1. All 6 Service Mode / SWDL screens must be registered in kPhase2PageScreens.
    const uint8_t kScreens[] = {0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5};
    for (unsigned i = 0; i < sizeof(kScreens); ++i) {
        CHECK(ScreenHasPhase2Page(kScreens[i]));
    }

    // 2. Exact 0xBD framing for SWDL start/exit/mode/entry/release commands.
    uint8_t msg4[4] = {};
    BuildServiceUpdateStartMsg(msg4);
    CHECK_EQ(msg4[0], 0xbd);
    CHECK_EQ(msg4[1], 0x08);
    CHECK_EQ(msg4[2], 0x00);
    CHECK_EQ(msg4[3], 0x00);

    BuildServiceUpdateExitMsg(msg4);
    CHECK_EQ(msg4[0], 0xbd);
    CHECK_EQ(msg4[1], 0x09);
    CHECK_EQ(msg4[2], 0x00);
    CHECK_EQ(msg4[3], 0x00);

    uint8_t msg5[5] = {};
    BuildServiceSWDownloadModeMsg(1, msg5);
    CHECK_EQ(msg5[0], 0xbd);
    CHECK_EQ(msg5[1], 0x05);
    CHECK_EQ(msg5[2], 0x00);
    CHECK_EQ(msg5[3], 0x01);
    CHECK_EQ(msg5[4], 1);

    BuildServiceSystemUpdateEntryMsg(0, msg5);
    CHECK_EQ(msg5[0], 0xbd);
    CHECK_EQ(msg5[1], 0x06);
    CHECK_EQ(msg5[2], 0x00);
    CHECK_EQ(msg5[3], 0x01);
    CHECK_EQ(msg5[4], 0);

    BuildServiceReleasePackageMsg(1, msg5);
    CHECK_EQ(msg5[0], 0xbd);
    CHECK_EQ(msg5[1], 0x07);
    CHECK_EQ(msg5[2], 0x00);
    CHECK_EQ(msg5[3], 0x01);
    CHECK_EQ(msg5[4], 1);

    // 3. Empty package list, invalid package slot, oversized version/detail/pkg strings,
    //    and progress > 100% clamping.
    ServiceRxEvent ev;
    const uint8_t empty_pkg1[2] = {1, 0};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, empty_pkg1, 2, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlReleasePkg1);
    CHECK_EQ(ev.text_len, 0);
    CHECK_EQ(ev.text[0], 0);

    const uint8_t empty_pkg2_s0[2] = {2, 1};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, empty_pkg2_s0, 2, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlReleasePkg2);
    CHECK_EQ(ev.pkg_slot, 0);
    CHECK_EQ(ev.text_len, 0);
    CHECK_EQ(ev.text[0], 0);

    const uint8_t empty_pkg2_s1[2] = {2, 2};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, empty_pkg2_s1, 2, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlReleasePkg2);
    CHECK_EQ(ev.pkg_slot, 1);
    CHECK_EQ(ev.text_len, 0);
    CHECK_EQ(ev.text[0], 0);

    const uint8_t bad_pkg2_0[2] = {2, 0};
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x01, bad_pkg2_0, 2, &ev));
    const uint8_t bad_pkg2_3[2] = {2, 3};
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x01, bad_pkg2_3, 2, &ev));
    const uint8_t trunc_pkg1[1] = {1};
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x01, trunc_pkg1, 1, &ev));
    const uint8_t trunc_detail[1] = {3};
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x01, trunc_detail, 1, &ev));

    uint8_t huge_pkg[150];
    huge_pkg[0] = 1;
    huge_pkg[1] = 0;
    for (int i = 2; i < 150; ++i) huge_pkg[i] = 'P';
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, huge_pkg, sizeof(huge_pkg), &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlReleasePkg1);
    CHECK_EQ(ev.text_len, 100);
    CHECK_EQ(ev.text[100], 0);

    uint8_t huge_ver[90];
    huge_ver[0] = 1;
    for (int i = 1; i < 90; ++i) huge_ver[i] = 'S';
    CHECK(DecodeServiceVmfMsg(0xbe, 0x00, huge_ver, sizeof(huge_ver), &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlInfo1);
    CHECK_EQ(ev.text_len, 62);
    CHECK_EQ(ev.text[62], 0);

    uint8_t huge_det[130];
    huge_det[0] = 3;
    huge_det[1] = 1;
    for (int i = 2; i < 130; ++i) huge_det[i] = 'D';
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, huge_det, sizeof(huge_det), &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlDetail);
    CHECK_EQ(ev.text_len, 99);
    CHECK_EQ(ev.text[99], 0);

    const uint8_t prog_over[1] = {150};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x04, prog_over, 1, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlProgress);
    CHECK_EQ(ev.progress, 100);

    const uint8_t prog_max[1] = {255};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x04, prog_max, 1, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlProgress);
    CHECK_EQ(ev.progress, 100);

    // 4. Cancel / abort mid-download (0xbe:0x01 {3,0}) and exit (0xbe:0x03)
    //    must route cleanly and leave no stuck state.
    const uint8_t abort_msg[2] = {3, 0};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x01, abort_msg, 2, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlAbortPushE2);
    CHECK(ev.set_update_btn_flag);

    const uint8_t clear_msg[1] = {0};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x03, clear_msg, 1, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlClearProgress);

    const uint8_t clear_fail[1] = {1};
    CHECK(DecodeServiceVmfMsg(0xbe, 0x03, clear_fail, 1, &ev));
    CHECK_EQ(ev.action, kServiceRxSwdlClearProgress);

    // Malformed/truncated 0xbe:0x03 must be rejected so swdl_progress_flag is
    // not cleared while screen 0xe3 remains open.
    const uint8_t clear_bad[1] = {2};
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x03, clear_bad, 1, &ev));
    CHECK(!DecodeServiceVmfMsg(0xbe, 0x03, clear_msg, 0, &ev));

    ServiceDataState sd;
    ServiceDataInit(&sd);
    ServiceDataSetProgress(&sd, 200);
    CHECK_EQ(sd.swdl_progress, 100);
    ServiceDataSetProgress(&sd, 0);
    CHECK_EQ(sd.swdl_progress, 0);
    ServiceDataSetInfo(&sd, 3, huge_ver + 1, 89);  // invalid slot must be ignored
    CHECK_EQ(sd.info_len[0], 0);
    CHECK_EQ(sd.info_len[1], 0);
    CHECK_EQ(sd.info_len[2], 0);
    ServiceDataSetReleasePkg(&sd, 2, huge_pkg + 2, 148);  // invalid slot must be ignored
    CHECK_EQ(sd.release_pkg_len[0], 0);
    CHECK_EQ(sd.release_pkg_len[1], 0);

    // 5. Bounds-checked radio monitor payload decode & progress/field-strength bar math.
    bool full = false;
    uint8_t mon_short[1] = {0x3b};
    CHECK(!DecodeServiceRadioMonitor(0x6f, 0x00, mon_short, 0, &sd, true, &full));
    CHECK(DecodeServiceRadioMonitor(0x6f, 0x00, mon_short, 1, &sd, true, &full));
    CHECK(full);
    CHECK_EQ(sd.eng_frequency, 0);
    CHECK_EQ(sd.field_strength, 0);

    uint8_t mon_full[23] = {};
    mon_full[0] = 0x3b;
    mon_full[1] = 0x7a;
    mon_full[2] = 0x26;  // 9850 -> 98.5 MHz
    const char ps_src[] = "BBC R1  ";
    memcpy(mon_full + 3, ps_src, 8);
    mon_full[11] = 55;
    mon_full[13] = 12;
    mon_full[14] = 4;
    mon_full[16] = 1;
    mon_full[17] = 68;
    CHECK(DecodeServiceRadioMonitor(0x6f, 0x00, mon_full, sizeof(mon_full), &sd, true, &full));
    CHECK(full);
    CHECK_EQ(sd.eng_frequency, 0x267a);
    CHECK_EQ(sd.eng_ps[0], 'B');
    CHECK_EQ(sd.eng_ps[4], 'R');
    CHECK_EQ(sd.signal_quality, 55);
    CHECK_EQ(sd.multipath, 12);
    CHECK_EQ(sd.nk, 4);
    CHECK_EQ(sd.antenna, 1);
    CHECK_EQ(sd.field_strength, 68);
    // Screen 0xe0 zeroes field_strength on 0x3b decode.
    CHECK(DecodeServiceRadioMonitor(0x6f, 0x00, mon_full, sizeof(mon_full), &sd, false, &full));
    CHECK(full);
    CHECK_EQ(sd.field_strength, 0);
    // Item 0x3d updates frequency only.
    const uint8_t mon_freq[3] = {0x3d, 0x20, 0x27};
    CHECK(DecodeServiceRadioMonitor(0x6f, 0x00, mon_freq, sizeof(mon_freq), &sd, false, &full));
    CHECK(!full);
    CHECK_EQ(sd.eng_frequency, 0x2720);
    CHECK_EQ(sd.signal_quality, 55);

    CHECK_EQ(ServiceSwdlProgressWidth(0), 0);
    CHECK_EQ(ServiceSwdlProgressWidth(50), 288);
    CHECK_EQ(ServiceSwdlProgressWidth(100), 576);
    CHECK_EQ(ServiceSwdlProgressWidth(150), 576);
    CHECK_EQ(ServiceSwdlProgressWidth(255), 576);

    CHECK_EQ(ServiceFmAmFieldWidth(0), 0);
    CHECK_EQ(ServiceFmAmFieldWidth(20), 0);
    CHECK_EQ(ServiceFmAmFieldWidth(21), 4);
    CHECK_EQ(ServiceFmAmFieldWidth(70), 232);
    CHECK_EQ(ServiceFmAmFieldWidth(120), 464);
    CHECK_EQ(ServiceFmAmFieldWidth(200), 464);
}

static void test_eol_diag_display_test_state() {
    // 1. All 4 Diag Display Test / EOL Test screens must be registered.
    const uint8_t kScreens[] = {0x25, 0x59, 0x27, 0x28};
    for (unsigned i = 0; i < sizeof(kScreens); ++i) {
        CHECK(ScreenHasPhase2Page(kScreens[i]));
    }
    CHECK_EQ(ScreenForPage(0x14), 0x59);

    // 2. PQ diag display test (0x25): 200-tick cycle 0->1->2->3->0 (0x00205358).
    uint8_t style = 0;
    uint8_t ticks = 200;
    uint8_t next_state = 0xff;
    for (int i = 0; i < 199; ++i) {
        CHECK(!DiagDisplayTestTick(&style, &ticks, &next_state));
    }
    CHECK_EQ(ticks, 1);
    CHECK(DiagDisplayTestTick(&style, &ticks, &next_state));
    CHECK_EQ(style, 1);
    CHECK_EQ(next_state, 1);
    CHECK_EQ(ticks, 200);
    CHECK_EQ(DiagDisplayTestNextStyle(0), 1);
    CHECK_EQ(DiagDisplayTestNextStyle(1), 2);
    CHECK_EQ(DiagDisplayTestNextStyle(2), 3);
    CHECK_EQ(DiagDisplayTestNextStyle(3), 0);

    // 3. MQB diag display test (0x59): patterns 1..9 -> state index 0..8 (0x002a3990).
    CHECK_EQ(DiagMqbDisplayTestStateIndex(0), -1);
    for (uint8_t p = 1; p <= 9; ++p) {
        CHECK_EQ(DiagMqbDisplayTestStateIndex(p), static_cast<int>(p - 1));
    }
    CHECK_EQ(DiagMqbDisplayTestStateIndex(10), -1);

    DiagDisplayTestState dt = {};
    const uint8_t dt_not_ready[5] = {0xa0, 0x01, 0x03, 0x00, 0x02};
    CHECK(!DecodeDiagDisplayTestCmd(dt_not_ready, 5, false, &dt));
    CHECK(!dt.show_screen_59);
    const uint8_t dt_bad_pat[5] = {0xa0, 0x01, 0x03, 0x00, 0x0a};
    CHECK(!DecodeDiagDisplayTestCmd(dt_bad_pat, 5, true, &dt));
    CHECK_EQ(dt.status, 0);
    const uint8_t dt_p7[5] = {0xa0, 0x01, 0x03, 0x02, 0x07};
    CHECK(DecodeDiagDisplayTestCmd(dt_p7, 5, true, &dt));
    CHECK_EQ(dt.status, 0xc0);
    CHECK_EQ(dt.color, 2);
    CHECK_EQ(dt.pattern, 7);
    CHECK(dt.show_screen_59);
    const uint8_t dt_p0[5] = {0xa0, 0x01, 0x03, 0x05, 0x00};
    CHECK(DecodeDiagDisplayTestCmd(dt_p0, 5, true, &dt));
    CHECK_EQ(dt.status, 0xc0);
    CHECK_EQ(dt.sub_pattern, 5);
    CHECK(dt.close_screen_59);
    const uint8_t dt_stop[5] = {0xa0, 0x01, 0x00, 0x00, 0x00};
    CHECK(DecodeDiagDisplayTestCmd(dt_stop, 5, true, &dt));
    CHECK_EQ(dt.status, 0);
    CHECK_EQ(dt.pattern, 0);
    CHECK(dt.close_screen_59);

    // 4. VDiagProxy 0xA0 / VBAPProxy 0xA4 response builders.
    uint8_t resp5[5] = {};
    BuildDiagEolResponse(0xa0, 0x01, 0x09, resp5);
    CHECK_EQ(resp5[0], 0xa0);
    CHECK_EQ(resp5[1], 0x01);
    CHECK_EQ(resp5[2], 0x00);
    CHECK_EQ(resp5[3], 0x01);
    CHECK_EQ(resp5[4], 0x09);

    uint8_t resp6[6] = {};
    BuildDiagStatusResponse0x14(0x00, 0x00, 0x00, 0xa0, 0x01, resp6);
    CHECK_EQ(resp6[4], 0x00);
    CHECK_EQ(resp6[5], 0x00);
    BuildDiagStatusResponse0x14(0xc0, 0x00, 0x00, 0xa0, 0x01, resp6);
    CHECK_EQ(resp6[4], 0xc0);
    CHECK_EQ(resp6[5], 0x00);
    BuildDiagStatusResponse0x14(0x00, 0xc0, 0x00, 0xa0, 0x01, resp6);
    CHECK_EQ(resp6[4], 0xc0);
    CHECK_EQ(resp6[5], 0x01);
    BuildDiagStatusResponse0x14(0x00, 0x00, 0xc0, 0xa0, 0x01, resp6);
    CHECK_EQ(resp6[4], 0xc0);
    CHECK_EQ(resp6[5], 0x02);
    BuildDiagStatusResponse0x14(0x00, 0xc0, 0xc0, 0xa0, 0x01, resp6);
    CHECK_EQ(resp6[4], 0xc0);
    CHECK_EQ(resp6[5], 0x03);

    uint8_t resp8[8] = {};
    BuildDiagTouchCheckResponse(false, resp8);
    CHECK_EQ(resp8[0], 0xa0);
    CHECK_EQ(resp8[1], 0x01);
    CHECK_EQ(resp8[2], 0x00);
    CHECK_EQ(resp8[3], 0x04);
    CHECK_EQ(resp8[6], 0x7c);
    CHECK_EQ(resp8[7], 0x01);
    BuildDiagTouchCheckResponse(true, resp8);
    CHECK_EQ(resp8[7], 0x00);

    // 4b. StepDiagTouchCheck (0x00064cf0) & UpdateDiagTouchState (0x00065308).
    DiagTouchTimerAction timer_act = kDiagTouchTimerNone;
    memset(resp8, 0, sizeof(resp8));
    CHECK(!StepDiagTouchCheck(1, 0, false, &timer_act, resp8));
    CHECK_EQ(timer_act, kDiagTouchTimerNone);
    CHECK(!StepDiagTouchCheck(2, 0, false, &timer_act, resp8));
    CHECK_EQ(timer_act, kDiagTouchTimerStart);
    CHECK(StepDiagTouchCheck(2, 0, true, &timer_act, resp8));
    CHECK_EQ(timer_act, kDiagTouchTimerStop);
    CHECK_EQ(resp8[7], 0x01);
    CHECK(StepDiagTouchCheck(2, 1, true, &timer_act, resp8));
    CHECK_EQ(timer_act, kDiagTouchTimerStop);
    CHECK_EQ(resp8[7], 0x00);
    CHECK(StepDiagTouchCheck(2, 1, false, &timer_act, resp8));
    CHECK_EQ(timer_act, kDiagTouchTimerNone);
    CHECK_EQ(resp8[7], 0x00);

    int32_t dt_state = 0;
    const int32_t s_rel1[3] = {2, 0, 0};
    const int32_t s_prs1[3] = {1, 0, 0};
    const int32_t s_mov1[3] = {3, 0, 0};
    const int32_t s_rel2[3] = {2, 2, 0};
    const int32_t s_rel3_part[3] = {2, 2, 0};
    const int32_t s_rel3_all[3] = {2, 2, 2};
    const int32_t s_prs3[3] = {0, 0, 1};
    CHECK(!UpdateDiagTouchState(1, 1, s_rel1, &dt_state));
    CHECK(!UpdateDiagTouchState(0, 1, s_prs1, &dt_state));
    CHECK(!UpdateDiagTouchState(0, 1, s_mov1, &dt_state));
    CHECK(UpdateDiagTouchState(0, 1, s_rel1, &dt_state));
    CHECK_EQ(dt_state, 1);
    CHECK(UpdateDiagTouchState(0, 1, s_prs1, &dt_state));
    CHECK_EQ(dt_state, 0);
    CHECK(UpdateDiagTouchState(0, 2, s_rel2, &dt_state));
    CHECK_EQ(dt_state, 1);
    CHECK(UpdateDiagTouchState(0, 3, s_prs3, &dt_state));
    CHECK_EQ(dt_state, 0);
    CHECK(!UpdateDiagTouchState(0, 3, s_rel3_part, &dt_state));
    CHECK_EQ(dt_state, 0);
    CHECK(UpdateDiagTouchState(0, 3, s_rel3_all, &dt_state));
    CHECK_EQ(dt_state, 1);

    BuildBapEolResponse(0x0c, 1, resp6);
    CHECK_EQ(resp6[0], 0xa4);
    CHECK_EQ(resp6[1], 0x14);
    CHECK_EQ(resp6[2], 0x00);
    CHECK_EQ(resp6[3], 0x02);
    CHECK_EQ(resp6[4], 0x0c);
    CHECK_EQ(resp6[5], 0x01);

    // 5. BAP 0x7b:0x06 / 0x7b:0x08 EOL test decoder (0x000b9970).
    BapEolAction act = {};
    const uint8_t bap_touch[3] = {0, 0, 0x0c};
    CHECK(!DecodeBapEolCmd(0x06, bap_touch, 2, &act));
    CHECK(DecodeBapEolCmd(0x06, bap_touch, 3, &act));
    CHECK(act.push_screen_28);
    CHECK(!act.send_resp);

    const uint8_t bap_style_ok[4] = {0, 0, 6, 2};
    CHECK(DecodeBapEolCmd(0x08, bap_style_ok, 4, &act));
    CHECK(act.send_resp);
    CHECK_EQ(act.resp_type, 6);
    CHECK_EQ(act.resp_ok, 1);
    CHECK(act.push_screen_27);
    CHECK(!act.close_screen_27);

    const uint8_t bap_style_bad[4] = {0, 0, 6, 5};
    CHECK(DecodeBapEolCmd(0x08, bap_style_bad, 4, &act));
    CHECK(act.send_resp);
    CHECK_EQ(act.resp_ok, 0);
    CHECK(!act.push_screen_27);

    const uint8_t bap_pat_ok[4] = {0, 0, 7, 9};
    CHECK(DecodeBapEolCmd(0x08, bap_pat_ok, 4, &act));
    CHECK_EQ(act.resp_type, 7);
    CHECK_EQ(act.resp_ok, 1);
    CHECK(act.push_screen_27);

    const uint8_t bap_pat_exit[4] = {0, 0, 7, 0xff};
    CHECK(DecodeBapEolCmd(0x08, bap_pat_exit, 4, &act));
    CHECK_EQ(act.resp_type, 7);
    CHECK_EQ(act.resp_ok, 1);
    CHECK(act.close_screen_27);

    const uint8_t bap_exit[4] = {0, 0, 11, 0};
    CHECK(DecodeBapEolCmd(0x08, bap_exit, 4, &act));
    CHECK_EQ(act.resp_type, 11);
    CHECK_EQ(act.resp_ok, 1);
    CHECK(act.close_screen_27);

    // 6. EOL test screen (0x27) style/pattern mapping & auto-cycle math.
    CHECK_EQ(EolTestStyleStateIndex(0), 0);
    CHECK_EQ(EolTestStyleStateIndex(2), 2);
    CHECK_EQ(EolTestStyleStateIndex(3), -1);
    CHECK_EQ(EolTestPatternStateIndex(0), -1);
    CHECK_EQ(EolTestPatternStateIndex(1), 0);
    CHECK_EQ(EolTestPatternStateIndex(14), 13);
    CHECK_EQ(EolTestPatternStateIndex(15), -1);
    CHECK_EQ(EolTestAutoCyclePattern(0), 1);
    CHECK_EQ(EolTestAutoCyclePattern(99), 1);
    CHECK_EQ(EolTestAutoCyclePattern(100), 2);
    CHECK_EQ(EolTestAutoCyclePattern(1300), 14);
    CHECK_EQ(EolTestAutoCyclePattern(1400), 1);

    // 7. EOL touch panel test (0x28) 5-zone hit-tag bitmask (0x003a534c).
    uint8_t mask = 0;
    const uint32_t kZoneTags[5] = {0x100003u, 0x100382u, 0x100383u, 0x100384u, 0x100385u};
    CHECK_EQ(EolTouchPanelTagBit(0x123456u), 0);
    for (int i = 0; i < 4; ++i) {
        mask |= EolTouchPanelTagBit(kZoneTags[i]);
        CHECK(mask != 0x1f);
    }
    mask |= EolTouchPanelTagBit(kZoneTags[0]);  // idempotent
    CHECK(mask != 0x1f);
    mask |= EolTouchPanelTagBit(kZoneTags[4]);
    CHECK_EQ(mask, 0x1f);

    // 8. m_eolTouchBlock (0xa1:0x09) & m_diagMode (0xa1:0x10) enforcement.
    CHECK(!EolTouchBlocked(0, 0));
    CHECK(EolTouchBlocked(1, 0));
    CHECK(EolTouchBlocked(0, 1));
    CHECK(EolTouchBlocked(1, 1));
    CHECK(!ShouldSwallowHardKeyForDiag(0, 0));
    CHECK(ShouldSwallowHardKeyForDiag(1, 0));
    CHECK(ShouldSwallowHardKeyForDiag(0, 1));
}

static void test_etm_main_version_audio() {
    // 1. All 8 Task 4 ETM screens are registered as phase-2 supported pages.
    const uint8_t kEtmScreens[8] = {0x39, 0x4e, 0x4d, 0x3e, 0x2a, 0x2b, 0x2c, 0x3f};
    for (unsigned i = 0; i < sizeof(kEtmScreens); ++i) {
        CHECK(ScreenHasPhase2Page(kEtmScreens[i]));
    }
    CHECK_EQ(ScreenForPage(0x0d), 0x39);
    CHECK(PageHasPhase2Screen(0x0d));

    // 2. VETMMainPage (0x39) and VETMSoftwarePage (0x3e) navigation targets.
    CHECK_EQ(EtmMainTargetScreen(0), 0x4e);
    CHECK_EQ(EtmMainTargetScreen(1), 0x34);
    CHECK_EQ(EtmMainTargetScreen(2), 0x3d);
    CHECK_EQ(EtmMainTargetScreen(3), 0x3b);
    CHECK_EQ(EtmMainTargetScreen(4), 0x3e);
    CHECK_EQ(EtmMainTargetScreen(5), 0);

    CHECK_EQ(EtmSoftwareTargetScreen(0), 0x43);
    CHECK_EQ(EtmSoftwareTargetScreen(1), 0x2b);
    CHECK_EQ(EtmSoftwareTargetScreen(2), 0x37);
    CHECK_EQ(EtmSoftwareTargetScreen(3), 0x41);
    CHECK_EQ(EtmSoftwareTargetScreen(4), 0x45);
    CHECK_EQ(EtmSoftwareTargetScreen(5), 0x40);
    CHECK_EQ(EtmSoftwareTargetScreen(6), 0x3c);
    CHECK_EQ(EtmSoftwareTargetScreen(7), 0x32);
    CHECK_EQ(EtmSoftwareTargetScreen(8), 0x29);
    CHECK_EQ(EtmSoftwareTargetScreen(9), 0);

    // 3. VETMMainPage Radio Monitor disable logic (BT call / CarPlay call / audio mode 9).
    CHECK(!EtmRadioMonitorDisabled(1, 0, 0));
    CHECK(EtmRadioMonitorDisabled(9, 0, 0));
    CHECK(EtmRadioMonitorDisabled(1, 1, 0));
    CHECK(!EtmRadioMonitorDisabled(12, 0, 0));
    CHECK(EtmRadioMonitorDisabled(12, 0, 3));
    CHECK(EtmRadioMonitorDisabled(12, 0, 5));

    // 4. VETMSoftwarePage App-Connect row visibility by region mode (0x0020a9fc).
    CHECK(EtmSoftwareRowVisible(0, 0, false, false, false));
    CHECK(EtmSoftwareRowVisible(5, 0, false, false, false));
    CHECK(!EtmSoftwareRowVisible(6, 0, true, true, true));
    CHECK(!EtmSoftwareRowVisible(7, 0, true, true, true));
    CHECK(!EtmSoftwareRowVisible(8, 0, true, true, true));
    CHECK(EtmSoftwareRowVisible(6, 1, true, false, false));
    CHECK(!EtmSoftwareRowVisible(7, 1, true, false, false));
    CHECK(!EtmSoftwareRowVisible(8, 1, true, false, false));
    CHECK(EtmSoftwareRowVisible(6, 2, true, true, true));
    CHECK(EtmSoftwareRowVisible(7, 2, false, true, false));
    CHECK(EtmSoftwareRowVisible(8, 2, false, false, true));

    // 5. VETMSoundSettingPage signed tone offset formatting (raw - 9, '+' for > 0).
    char buf[24];
    EtmFormatSignedToneOffset(0, buf);
    CHECK_EQ(strcmp(buf, "-9"), 0);
    EtmFormatSignedToneOffset(9, buf);
    CHECK_EQ(strcmp(buf, "0"), 0);
    EtmFormatSignedToneOffset(10, buf);
    CHECK_EQ(strcmp(buf, "+1"), 0);
    EtmFormatSignedToneOffset(18, buf);
    CHECK_EQ(strcmp(buf, "+9"), 0);

    // 6. VETMAudioFwPage formatting (speed / 100 km/h, mic mV with no space, Yes/No).
    EtmFormatGalaSpeedKmh(0, buf);
    CHECK_EQ(strcmp(buf, "0 km/h"), 0);
    EtmFormatGalaSpeedKmh(12345, buf);
    CHECK_EQ(strcmp(buf, "123 km/h"), 0);
    EtmFormatMicLevelMv(0, buf);
    CHECK_EQ(strcmp(buf, "0mV"), 0);
    EtmFormatMicLevelMv(425, buf);
    CHECK_EQ(strcmp(buf, "425mV"), 0);
    CHECK_EQ(strcmp(EtmYesNo(0), "No"), 0);
    CHECK_EQ(strcmp(EtmYesNo(1), "Yes"), 0);
    CHECK_EQ(strcmp(EtmYesNo(2), "No"), 0);

    // 7. Loudness TX request format matches stock 0x00049520.
    uint8_t msg[8] = {};
    CHECK_EQ(BuildAudioRequest(0x11, 1, 4, msg), 7);
    const uint8_t kLoudOn[7] = {0x3e, 0x00, 0x00, 0x03, 0x11, 0x3f, 0x01};
    CHECK_EQ(memcmp(msg, kLoudOn, sizeof(kLoudOn)), 0);
}

static void test_etm_tuner_range_and_vmf() {
    // 1. All 7 Task 5 ETM radio/tuner screens are registered in kPhase2PageScreens.
    const uint8_t kScreens[7] = {0x3d, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c};
    for (unsigned i = 0; i < sizeof(kScreens); ++i) {
        CHECK(ScreenHasPhase2Page(kScreens[i]));
    }

    // 2. Speller input rules (0x002281d8): max len 5, reject leading '.' / '0', max 1 decimal digit.
    CHECK(EtmSpellerInputAllowed("", "9"));
    CHECK(!EtmSpellerInputAllowed("", "."));
    CHECK(!EtmSpellerInputAllowed("", "0"));
    CHECK(EtmSpellerInputAllowed("9", "5"));
    CHECK(EtmSpellerInputAllowed("95", "."));
    CHECK(!EtmSpellerInputAllowed("95.", "."));
    CHECK(EtmSpellerInputAllowed("95.", "5"));
    CHECK(!EtmSpellerInputAllowed("95.5", "0"));
    CHECK(!EtmSpellerInputAllowed("108.0", "1"));

    // 3. Speller frequency range validation (0x00226b2c), PQ (region 2) & non-PQ fallback.
    const uint8_t kLimits[10] = {0xfc, 0x21, 0x30, 0x2a, 0x13, 0x02, 0x42, 0x06, 10, 9};
    uint16_t parsed = 0x1234;
    CHECK(EtmValidateSpellerFreq("95.5", false, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 9550);
    CHECK(EtmValidateSpellerFreq("101.1", false, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 10110);
    CHECK(EtmValidateSpellerFreq("87.0", false, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 8700);
    CHECK(EtmValidateSpellerFreq("108.0", false, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 10800);
    CHECK(!EtmValidateSpellerFreq("", false, 2, kLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("86.9", false, 2, kLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("108.1", false, 2, kLimits, &parsed));
    CHECK(EtmValidateSpellerFreq("95.5", false, 0, kLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("86.5", false, 0, kLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("108.5", false, 0, kLimits, &parsed));

    CHECK(EtmValidateSpellerFreq("531", true, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 531);
    CHECK(EtmValidateSpellerFreq("1602", true, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 1602);
    CHECK(!EtmValidateSpellerFreq("532", true, 2, kLimits, &parsed));  // not multiple of step 9
    CHECK(!EtmValidateSpellerFreq("522", true, 2, kLimits, &parsed));  // below min 531
    CHECK(!EtmValidateSpellerFreq("1611", true, 2, kLimits, &parsed)); // above max 1602
    CHECK(!EtmValidateSpellerFreq("", true, 2, kLimits, &parsed));
    CHECK(EtmValidateSpellerFreq("999", true, 0, kLimits, &parsed));
    CHECK_EQ(parsed, 999);
    CHECK(!EtmValidateSpellerFreq("1000", true, 0, kLimits, &parsed));
    // Trailing dot, two decimal digits, non-digit input, and zeroed band_limits (region 2).
    CHECK(EtmValidateSpellerFreq("95.", false, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 9500);
    CHECK(EtmValidateSpellerFreq("95.55", false, 2, kLimits, &parsed));
    CHECK_EQ(parsed, 9555);
    CHECK(!EtmValidateSpellerFreq("95.555", false, 2, kLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq(".", false, 2, kLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("95a", false, 2, kLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("9a9", true, 2, kLimits, &parsed));
    uint8_t kZeroLimits[10];
    memset(kZeroLimits, 0, sizeof(kZeroLimits));
    CHECK(!EtmValidateSpellerFreq("95.5", false, 2, kZeroLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("0", false, 2, kZeroLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("999", true, 2, kZeroLimits, &parsed));
    CHECK(!EtmValidateSpellerFreq("0", true, 2, kZeroLimits, &parsed));

    // 4. Special setup parameter bounds & no-corruption clamping (0x0021ae10 / 0x0021aff8).
    uint8_t setting[0x1a];
    memset(setting, 0, sizeof(setting));
    setting[1] = 1;       // IF BW min 1, max 15
    setting[2] = 0;       // High-Cut static (inverted): 0..-12 displayed (byte 0..12)
    setting[3] = 0;       // High-Cut dynamic: table index 0..10
    setting[4] = 0;       // Soft mute: 0..20 step 2
    setting[5] = 0xd8;    // -40 signed int8
    setting[6] = 6;       // -3dB limiter: 6..20 step 1
    setting[7] = 80;      // AGC starting point: 80..110 step 2
    setting[8] = 20;      // Mono/Stereo transition: 20..40 step 2
    setting[10] = 5;      // Mono/Stereo blending u16 LE [10..11]: 5..30 step 1
    setting[11] = 0;
    setting[12] = 50;     // Q-Level List in: 50..80 step 5
    setting[13] = 20;     // Q-Level List out: 20..60 step 5
    setting[14] = 7;      // AM acceptance clamps 7 -> 6 on dec
    setting[15] = 0;      // Noise blanker: 0..100 step 5
    setting[17] = 50;     // De-emphasis 50 <-> 75
    uint8_t off_idx = 0;
    // Param 1: IF BW
    CHECK(!EtmSpecialSetupStep(setting, 1, false, &off_idx));
    CHECK_EQ(setting[1], 1);
    CHECK(EtmSpecialSetupStep(setting, 1, true, &off_idx));
    CHECK_EQ(setting[1], 2);
    setting[1] = 15;
    CHECK(!EtmSpecialSetupStep(setting, 1, true, &off_idx));
    // Param 2: High-Cut static (inverted: inc decrements byte toward 0, dec increments toward 12)
    CHECK(!EtmSpecialSetupStep(setting, 2, true, &off_idx));
    CHECK_EQ(setting[2], 0);
    CHECK(EtmSpecialSetupStep(setting, 2, false, &off_idx));
    CHECK_EQ(setting[2], 1);
    setting[2] = 12;
    CHECK(!EtmSpecialSetupStep(setting, 2, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 2, true, &off_idx));
    CHECK_EQ(setting[2], 11);
    // Param 3: High-Cut dynamic (tracks off_station_idx 0..10)
    CHECK(!EtmSpecialSetupStep(setting, 3, true, 0));
    CHECK(!EtmSpecialSetupStep(setting, 3, false, &off_idx));
    CHECK_EQ(off_idx, 0);
    CHECK(EtmSpecialSetupStep(setting, 3, true, &off_idx));
    CHECK_EQ(off_idx, 1);
    CHECK_EQ(setting[3], 1);
    off_idx = 10;
    CHECK(!EtmSpecialSetupStep(setting, 3, true, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 3, false, &off_idx));
    CHECK_EQ(off_idx, 9);
    CHECK_EQ(setting[3], 9);
    // Param 4: Soft mute 0..20 step 2
    CHECK(!EtmSpecialSetupStep(setting, 4, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 4, true, &off_idx));
    CHECK_EQ(setting[4], 2);
    setting[4] = 20;
    CHECK(!EtmSpecialSetupStep(setting, 4, true, &off_idx));
    // Param 5: Off station noise -40..-10 step 2
    CHECK(!EtmSpecialSetupStep(setting, 5, false, &off_idx));
    CHECK_EQ(static_cast<int8_t>(setting[5]), -40);
    CHECK(EtmSpecialSetupStep(setting, 5, true, &off_idx));
    CHECK_EQ(static_cast<int8_t>(setting[5]), -38);
    setting[5] = 0xf6; // -10
    CHECK(!EtmSpecialSetupStep(setting, 5, true, &off_idx));
    // Param 6: -3dB limiter 6..20 step 1
    CHECK(!EtmSpecialSetupStep(setting, 6, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 6, true, &off_idx));
    CHECK_EQ(setting[6], 7);
    setting[6] = 20;
    CHECK(!EtmSpecialSetupStep(setting, 6, true, &off_idx));
    // Param 7: AGC starting point 80..110 step 2
    CHECK(!EtmSpecialSetupStep(setting, 7, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 7, true, &off_idx));
    CHECK_EQ(setting[7], 82);
    setting[7] = 110;
    CHECK(!EtmSpecialSetupStep(setting, 7, true, &off_idx));
    // Param 8: Mono/Stereo transition 20..40 step 2
    CHECK(!EtmSpecialSetupStep(setting, 8, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 8, true, &off_idx));
    CHECK_EQ(setting[8], 22);
    setting[8] = 40;
    CHECK(!EtmSpecialSetupStep(setting, 8, true, &off_idx));
    // Param 9: Mono/Stereo blending u16 LE [10..11], 5..30 step 1
    CHECK(!EtmSpecialSetupStep(setting, 9, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 9, true, &off_idx));
    CHECK_EQ(setting[10], 6);
    CHECK_EQ(setting[11], 0);
    setting[10] = 30; setting[11] = 0;
    CHECK(!EtmSpecialSetupStep(setting, 9, true, &off_idx));
    // Param 10: Q-Level List in 50..80 step 5
    CHECK(!EtmSpecialSetupStep(setting, 10, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 10, true, &off_idx));
    CHECK_EQ(setting[12], 55);
    setting[12] = 80;
    CHECK(!EtmSpecialSetupStep(setting, 10, true, &off_idx));
    // Param 11: Q-Level List out 20..60 step 5
    CHECK(!EtmSpecialSetupStep(setting, 11, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 11, true, &off_idx));
    CHECK_EQ(setting[13], 25);
    setting[13] = 60;
    CHECK(!EtmSpecialSetupStep(setting, 11, true, &off_idx));
    // Param 12: AM acceptance 6..32 step 2 (clamps 7->6, 31->32)
    CHECK(EtmSpecialSetupStep(setting, 12, false, &off_idx));
    CHECK_EQ(setting[14], 6);
    CHECK(!EtmSpecialSetupStep(setting, 12, false, &off_idx));
    CHECK_EQ(setting[14], 6);
    setting[14] = 31;
    CHECK(EtmSpecialSetupStep(setting, 12, true, &off_idx));
    CHECK_EQ(setting[14], 32);
    CHECK(!EtmSpecialSetupStep(setting, 12, true, &off_idx));
    // Param 13: Noise blanker 0..100 step 5
    CHECK(!EtmSpecialSetupStep(setting, 13, false, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 13, true, &off_idx));
    CHECK_EQ(setting[15], 5);
    setting[15] = 100;
    CHECK(!EtmSpecialSetupStep(setting, 13, true, &off_idx));
    // Param 14: De-emphasis 50 <-> 75
    CHECK(EtmSpecialSetupStep(setting, 14, true, &off_idx));
    CHECK_EQ(setting[17], 75);
    CHECK(!EtmSpecialSetupStep(setting, 14, true, &off_idx));
    CHECK(EtmSpecialSetupStep(setting, 14, false, &off_idx));
    CHECK_EQ(setting[17], 50);

    // 5. Adjust value (0x4b) bounds, step, and cancel-without-write safety (0x00224a10 / 0x00224b5c).
    uint8_t orig[0x1a];
    memset(orig, 0xaa, sizeof(orig));
    uint8_t work[0x1a];
    memcpy(work, orig, sizeof(work));
    EtmAdjustSpec spec = {};
    // Type 0: bytes [18..19] u16 LE, 0..255 step 5 (incl. non-multiple clamping).
    work[18] = 0; work[19] = 0;
    CHECK(EtmAdjustLoadSpec(0, work, &spec));
    CHECK_EQ(spec.min_val, 0);
    CHECK_EQ(spec.max_val, 255);
    CHECK_EQ(spec.step, 5);
    CHECK_EQ(spec.value, 0);
    CHECK(!EtmAdjustApplyStep(0, &spec, false, work));
    CHECK_EQ(spec.value, 0);
    CHECK(EtmAdjustApplyStep(0, &spec, true, work));
    CHECK_EQ(spec.value, 5);
    CHECK_EQ(work[18], 5);
    CHECK_EQ(work[19], 0);
    work[18] = 253; work[19] = 0;
    CHECK(EtmAdjustLoadSpec(0, work, &spec));
    CHECK(EtmAdjustApplyStep(0, &spec, true, work));
    CHECK_EQ(spec.value, 255);
    CHECK_EQ(work[18], 255);
    CHECK_EQ(work[19], 0);
    CHECK(!EtmAdjustApplyStep(0, &spec, true, work));
    // Unrelated bytes remain untouched.
    CHECK_EQ(work[0], 0xaa);
    CHECK_EQ(work[25], 0xaa);
    // Type 1: bytes [20..21] u16 LE, 250..750 step 50.
    work[20] = 0xee; work[21] = 0x02; // 750
    CHECK(EtmAdjustLoadSpec(1, work, &spec));
    CHECK_EQ(spec.value, 750);
    CHECK(!EtmAdjustApplyStep(1, &spec, true, work));
    CHECK(EtmAdjustApplyStep(1, &spec, false, work));
    CHECK_EQ(spec.value, 700);
    // Type 2: byte [22], 3..10 step 1.
    work[22] = 3;
    CHECK(EtmAdjustLoadSpec(2, work, &spec));
    CHECK_EQ(spec.min_val, 3);
    CHECK_EQ(spec.max_val, 10);
    CHECK_EQ(spec.step, 1);
    CHECK(!EtmAdjustApplyStep(2, &spec, false, work));
    CHECK(EtmAdjustApplyStep(2, &spec, true, work));
    CHECK_EQ(work[22], 4);
    work[22] = 10;
    CHECK(EtmAdjustLoadSpec(2, work, &spec));
    CHECK(!EtmAdjustApplyStep(2, &spec, true, work));
    // Type 3: byte [23], 5..15 step 1.
    work[23] = 5;
    CHECK(EtmAdjustLoadSpec(3, work, &spec));
    CHECK_EQ(spec.min_val, 5);
    CHECK_EQ(spec.max_val, 15);
    CHECK_EQ(spec.step, 1);
    CHECK(!EtmAdjustApplyStep(3, &spec, false, work));
    CHECK(EtmAdjustApplyStep(3, &spec, true, work));
    CHECK_EQ(work[23], 6);
    work[23] = 15;
    CHECK(EtmAdjustLoadSpec(3, work, &spec));
    CHECK(!EtmAdjustApplyStep(3, &spec, true, work));
    // Type 4: byte [24], 5..15 step 1.
    work[24] = 5;
    CHECK(EtmAdjustLoadSpec(4, work, &spec));
    CHECK_EQ(spec.min_val, 5);
    CHECK_EQ(spec.max_val, 15);
    CHECK_EQ(spec.step, 1);
    CHECK(!EtmAdjustApplyStep(4, &spec, false, work));
    CHECK(EtmAdjustApplyStep(4, &spec, true, work));
    CHECK_EQ(work[24], 6);
    work[24] = 15;
    CHECK(EtmAdjustLoadSpec(4, work, &spec));
    CHECK(!EtmAdjustApplyStep(4, &spec, true, work));
    // Type 5: brightness 1..100 step 1, never touches setting block.
    memcpy(work, orig, sizeof(work));
    CHECK(EtmAdjustLoadSpec(5, work, &spec));
    spec.value = 100;
    CHECK(!EtmAdjustApplyStep(5, &spec, true, work));
    CHECK(EtmAdjustApplyStep(5, &spec, false, work));
    CHECK_EQ(spec.value, 99);
    CHECK_EQ(memcmp(work, orig, sizeof(orig)), 0);

    // 6. Radio monitor formatting helpers (0x00214bb0): unsigned CO, ANT, bounded IB.
    CHECK_EQ(EtmRadioMonitorCo(48, 48), 2);
    CHECK_EQ(EtmRadioMonitorCo(240, 240), 10);
    CHECK_EQ(strcmp(EtmRadioMonitorAnt(1), "S"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorAnt(2), "S"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorAnt(4), "A"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorAnt(3), "O"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorAnt(0), "O"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorIb(true, 0), "--"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorIb(true, 15), "13.6"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorIb(true, 255), "--"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorIb(false, 0), "55"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorIb(false, 15), "314"), 0);
    CHECK_EQ(strcmp(EtmRadioMonitorIb(false, 255), "55"), 0);

    // 7. VAMFMProxy ETM command wire format (0x30 band, 0x31 query, 0x65 freq).
    uint8_t cmd_buf[5 + 0x1a];
    CHECK_EQ(EtmBuildItem32Frame(work, cmd_buf), 31);
    CHECK_EQ(cmd_buf[0], 0x8f);
    CHECK_EQ(cmd_buf[1], 0x22);
    CHECK_EQ(cmd_buf[2], 0x00);
    CHECK_EQ(cmd_buf[3], 0x1b);
    CHECK_EQ(cmd_buf[4], 0x32);
    CHECK_EQ(memcmp(cmd_buf + 5, work, 0x1a), 0);
    const AmfmCmd c30 = AmfmCmdBand(1);
    CHECK_EQ(c30.len, 6);
    CHECK_EQ(c30.b[4], 0x30);
    CHECK_EQ(c30.b[5], 1);
    const AmfmCmd c31 = AmfmCmdBandQuery31();
    CHECK_EQ(c31.len, 5);
    CHECK_EQ(c31.b[4], 0x31);
    const AmfmCmd c65 = AmfmCmdSetFrequency(9550);
    CHECK_EQ(c65.len, 7);
    CHECK_EQ(c65.b[4], 0x65);
    CHECK_EQ(c65.b[5], 0x25);
    CHECK_EQ(c65.b[6], 0x4e);
}

static void test_etm_hw_power_spellers() {
    // 1. All 9 Phase 3h Task 6 screens registered.
    const uint8_t screens[9] = {0x34, 0x35, 0x36, 0x37, 0x38, 0x42, 0x43, 0x44, 0x46};
    for (unsigned i = 0; i < sizeof(screens); ++i) {
        CHECK(ScreenHasPhase2Page(screens[i]));
    }

    // 2. Power speller (0x44) numeric validation (1..3600, 1..30, 1..120, 1..120).
    uint16_t pv = 0xffff;
    CHECK(EtmValidatePowerSpellerValue(1, "1", &pv)); CHECK_EQ(pv, 1);
    CHECK(EtmValidatePowerSpellerValue(1, "3600", &pv)); CHECK_EQ(pv, 3600);
    CHECK(!EtmValidatePowerSpellerValue(1, "0", &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, "3601", &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, "12345", &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, "", &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, "12.5", &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, "-5", &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, "12a", &pv));

    CHECK(EtmValidatePowerSpellerValue(2, "1", &pv)); CHECK_EQ(pv, 1);
    CHECK(EtmValidatePowerSpellerValue(2, "30", &pv)); CHECK_EQ(pv, 30);
    CHECK(!EtmValidatePowerSpellerValue(2, "0", &pv));
    CHECK(!EtmValidatePowerSpellerValue(2, "31", &pv));
    CHECK(!EtmValidatePowerSpellerValue(2, "1000", &pv));

    CHECK(EtmValidatePowerSpellerValue(3, "1", &pv)); CHECK_EQ(pv, 1);
    CHECK(EtmValidatePowerSpellerValue(3, "120", &pv)); CHECK_EQ(pv, 120);
    CHECK(!EtmValidatePowerSpellerValue(3, "0", &pv));
    CHECK(!EtmValidatePowerSpellerValue(3, "121", &pv));

    CHECK(EtmValidatePowerSpellerValue(4, "1", &pv)); CHECK_EQ(pv, 1);
    CHECK(EtmValidatePowerSpellerValue(4, "120", &pv)); CHECK_EQ(pv, 120);
    CHECK(!EtmValidatePowerSpellerValue(4, "0", &pv));
    CHECK(!EtmValidatePowerSpellerValue(4, "121", &pv));
    CHECK(!EtmValidatePowerSpellerValue(0, "10", &pv));
    CHECK(!EtmValidatePowerSpellerValue(5, "10", &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, 0, &pv));
    CHECK(!EtmValidatePowerSpellerValue(1, "10", 0));

    // 3. Exact stock VMF 0x8f:0x27 power-timer set/get frames.
    uint8_t pbuf[7];
    memset(pbuf, 0, sizeof(pbuf));
    CHECK_EQ(EtmBuildPowerTimerSetFrame(1, 0x012c, pbuf), 7);
    const uint8_t exp_set1[7] = {0x8f, 0x27, 0x00, 0x03, 0x0b, 0x01, 0x2c};
    CHECK_EQ(memcmp(pbuf, exp_set1, 7), 0);
    CHECK_EQ(EtmBuildPowerTimerSetFrame(1, 3601, pbuf), 0);
    CHECK_EQ(EtmBuildPowerTimerSetFrame(1, 0, pbuf), 0);

    CHECK_EQ(EtmBuildPowerTimerSetFrame(2, 15, pbuf), 6);
    const uint8_t exp_set2[6] = {0x8f, 0x27, 0x00, 0x02, 0x15, 15};
    CHECK_EQ(memcmp(pbuf, exp_set2, 6), 0);
    CHECK_EQ(EtmBuildPowerTimerSetFrame(2, 31, pbuf), 0);

    CHECK_EQ(EtmBuildPowerTimerSetFrame(3, 60, pbuf), 6);
    const uint8_t exp_set3[6] = {0x8f, 0x27, 0x00, 0x02, 0x17, 60};
    CHECK_EQ(memcmp(pbuf, exp_set3, 6), 0);
    CHECK_EQ(EtmBuildPowerTimerSetFrame(3, 121, pbuf), 0);

    CHECK_EQ(EtmBuildPowerTimerSetFrame(4, 45, pbuf), 6);
    const uint8_t exp_set4[6] = {0x8f, 0x27, 0x00, 0x02, 0x0c, 45};
    CHECK_EQ(memcmp(pbuf, exp_set4, 6), 0);
    CHECK_EQ(EtmBuildPowerTimerSetFrame(4, 121, pbuf), 0);
    CHECK_EQ(EtmBuildPowerTimerSetFrame(5, 1, pbuf), 0);

    uint8_t gbuf[5];
    CHECK_EQ(EtmBuildPowerTimerGetFrame(1, gbuf), 5); CHECK_EQ(gbuf[4], 0x0e);
    CHECK_EQ(EtmBuildPowerTimerGetFrame(2, gbuf), 5); CHECK_EQ(gbuf[4], 0x16);
    CHECK_EQ(EtmBuildPowerTimerGetFrame(3, gbuf), 5); CHECK_EQ(gbuf[4], 0x18);
    CHECK_EQ(EtmBuildPowerTimerGetFrame(4, gbuf), 5); CHECK_EQ(gbuf[4], 0x0f);
    CHECK_EQ(EtmBuildPowerTimerGetFrame(0, gbuf), 0);

    // 4. Drive-level speller (0x42) allows only {0, 1, 2, 4, 8, 16}.
    uint8_t dl = 0xff;
    const uint8_t valid_dl[6] = {0, 1, 2, 4, 8, 16};
    const char* valid_dl_s[6] = {"0", "1", "2", "4", "8", "16"};
    for (int i = 0; i < 6; ++i) {
        CHECK(EtmValidateDriveLevel(valid_dl_s[i], &dl));
        CHECK_EQ(dl, valid_dl[i]);
    }
    const char* bad_dl[9] = {"", "3", "5", "6", "15", "17", "32", "-1", "016"};
    for (int i = 0; i < 9; ++i) {
        CHECK(!EtmValidateDriveLevel(bad_dl[i], &dl));
    }
    CHECK(!EtmValidateDriveLevel(0, &dl));
    CHECK(!EtmValidateDriveLevel("4", 0));

    uint8_t aa_buf[14];
    CHECK_EQ(EtmBuildAaOptionFrame(1, 0, 8, aa_buf), 14);
    const uint8_t exp_aa[14] = {0x8c, 0x01, 0x00, 0x0a, 0x72, 0x61, 0x00, 0x00, 0x00, 0x00, 0x03, 1, 0, 8};
    CHECK_EQ(memcmp(aa_buf, exp_aa, 14), 0);

    // 5. Hardware time formatting (0x00245c40): all 4 (f0, f1) modes.
    char tbuf[32];
    EtmFormatHardwareTime(0, 0, 2026, 12, 29, 9, 5, 3, tbuf);
    CHECK_EQ(strcmp(tbuf, ""), 0);
    EtmFormatHardwareTime(0, 1, 2026, 12, 29, 9, 5, 3, tbuf);
    CHECK_EQ(strcmp(tbuf, "09:05:03"), 0);
    EtmFormatHardwareTime(1, 0, 2026, 12, 29, 9, 5, 3, tbuf);
    CHECK_EQ(strcmp(tbuf, "2026/12/29"), 0);
    EtmFormatHardwareTime(1, 1, 2026, 12, 29, 9, 5, 3, tbuf);
    CHECK_EQ(strcmp(tbuf, "09:05 /29.12.2026"), 0);

    // 6. SD picture filename filter (0x00228b34).
    CHECK(EtmIsPictureFilename("a.bmp"));
    CHECK(EtmIsPictureFilename("A.BMP"));
    CHECK(EtmIsPictureFilename("a.png"));
    CHECK(EtmIsPictureFilename("A.PNG"));
    CHECK(EtmIsPictureFilename("a.jpg"));
    CHECK(EtmIsPictureFilename("A.JPG"));
    CHECK(EtmIsPictureFilename("a.jpeg"));
    CHECK(EtmIsPictureFilename("A.JPEG"));
    CHECK(!EtmIsPictureFilename("a.gif"));
    CHECK(!EtmIsPictureFilename("a.bmp.txt"));
    CHECK(!EtmIsPictureFilename(""));
    CHECK(!EtmIsPictureFilename(0));

    // 7. Touch coordinate readout formatting (0x0022b9cc).
    char cbuf[24];
    EtmFormatTouchCoord('X', 320, cbuf);
    CHECK_EQ(strcmp(cbuf, "X: 320"), 0);
    EtmFormatTouchCoord('Y', 210, cbuf);
    CHECK_EQ(strcmp(cbuf, "Y: 210"), 0);
    EtmFormatTouchCoord('X', 0, cbuf);
    CHECK_EQ(strcmp(cbuf, "X: 0"), 0);
}

static void test_etm_bt_car_media_data() {
    // 1. All 10 Task 7 screens are registered as Phase 2/3 pages.
    const uint8_t kScreens[10] = {0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x3a, 0x3b, 0x40, 0x41, 0x45};
    for (unsigned i = 0; i < 10; ++i) {
        CHECK(ScreenHasPhase2Page(kScreens[i]));
    }

    // 2. Car speed & battery formatting (0x0023cc20).
    char buf[24] = {};
    EtmFormatCarSpeed(8500, buf);
    CHECK_EQ(strcmp(buf, "85 km/h"), 0);
    EtmFormatCarSpeed(99, buf);
    CHECK_EQ(strcmp(buf, "0 km/h"), 0);
    EtmFormatCarBattery(124, buf);
    CHECK_EQ(strcmp(buf, "12.4 V"), 0);
    EtmFormatCarBattery(0, buf);
    CHECK_EQ(strcmp(buf, "0.0 V"), 0);

    // 3. Media monitor strings (0x0023edb8; stock typo "Unreadble" preserved).
    CHECK_EQ(strcmp(EtmMediaTypeName(0), "Unknown"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(1), "CDDA"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(2), "CD ROM"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(3), "File System"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(4), "RCP"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(5), "Empty"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(6), "Unreadble"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(7), "Loading"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(8), "Reloading"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(9), "Unsupport"), 0);
    CHECK_EQ(strcmp(EtmMediaTypeName(10), "Unknown"), 0);

    CHECK_EQ(strcmp(EtmMediaCategoryName(1), "Audio"), 0);
    CHECK_EQ(strcmp(EtmMediaCategoryName(0), "Unknown"), 0);

    CHECK_EQ(strcmp(EtmMediaErrorName(0), "Unknown"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(1), "No playable files"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(2), "Busy"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(3), "Error"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(4), "Playing"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(5), "Empty"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(6), "Unreadable"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(7), "Copy protected"), 0);
    CHECK_EQ(strcmp(EtmMediaErrorName(8), "Unknown"), 0);

    // 4. Media file info codecs, channels & BE16 record decode (0x00240c90, 0x000d9360).
    CHECK_EQ(strcmp(EtmMediaCodecName(0), "CDDA"), 0);
    CHECK_EQ(strcmp(EtmMediaCodecName(1), "MP3"), 0);
    CHECK_EQ(strcmp(EtmMediaCodecName(2), "WMA"), 0);
    CHECK_EQ(strcmp(EtmMediaCodecName(3), "AAC"), 0);
    CHECK_EQ(strcmp(EtmMediaCodecName(4), "WAVE"), 0);
    CHECK_EQ(strcmp(EtmMediaCodecName(5), "OGG"), 0);
    CHECK_EQ(strcmp(EtmMediaCodecName(6), "Unknown"), 0);

    CHECK_EQ(strcmp(EtmMediaChannelName(0), "MONO"), 0);
    CHECK_EQ(strcmp(EtmMediaChannelName(1), "STEREO"), 0);
    CHECK_EQ(strcmp(EtmMediaChannelName(2), "Unknown"), 0);

    const uint8_t raw_rec[7] = {2, 1, 0xac, 0x44, 0x01, 0x40, 1};
    uint8_t dev = 0, codec = 0, ch = 0;
    uint16_t sr = 0, br = 0;
    EtmDecodeMediaRecord(raw_rec, &dev, &codec, &sr, &br, &ch);
    CHECK_EQ(dev, 2);
    CHECK_EQ(codec, 1);
    CHECK_EQ(sr, 44100);
    CHECK_EQ(br, 320);
    CHECK_EQ(ch, 1);
}

static void test_etm_projection_diag_screens() {
    // Task 8: ETM projection diagnostic screens 0x29, 0x32, 0x33, 0x3c.
    CHECK_EQ(EtmSoftwareTargetScreen(6), 0x3c);
    CHECK_EQ(EtmSoftwareTargetScreen(7), 0x32);
    CHECK_EQ(EtmSoftwareTargetScreen(8), 0x29);
    CHECK(ScreenHasPhase2Page(0x29));
    CHECK(ScreenHasPhase2Page(0x32));
    CHECK(ScreenHasPhase2Page(0x33));
    CHECK(ScreenHasPhase2Page(0x3c));

    char bits[6];
    EtmFormatAaDriveLevelBits(0, bits);
    CHECK_EQ(strcmp(bits, "00000"), 0);
    EtmFormatAaDriveLevelBits(1, bits);
    CHECK_EQ(strcmp(bits, "00001"), 0);
    EtmFormatAaDriveLevelBits(2, bits);
    CHECK_EQ(strcmp(bits, "00010"), 0);
    EtmFormatAaDriveLevelBits(4, bits);
    CHECK_EQ(strcmp(bits, "00100"), 0);
    EtmFormatAaDriveLevelBits(8, bits);
    CHECK_EQ(strcmp(bits, "01000"), 0);
    EtmFormatAaDriveLevelBits(16, bits);
    CHECK_EQ(strcmp(bits, "10000"), 0);
    EtmFormatAaDriveLevelBits(0x1f, bits);
    CHECK_EQ(strcmp(bits, "11111"), 0);

    CHECK_EQ(strcmp(EtmMirrorLinkCertName(0), "CCC_DAP"), 0);
    CHECK_EQ(strcmp(EtmMirrorLinkCertName(1), "CTS_DAB"), 0);
    CHECK_EQ(strcmp(EtmMirrorLinkCertName(2), ""), 0);

    CHECK(!EtmMirrorLinkShowOptions(0));
    CHECK(EtmMirrorLinkShowOptions(1));
    CHECK(EtmMirrorLinkShowOptions(2));
    CHECK(!EtmMirrorLinkShowOptions(3));

    CHECK_EQ(EtmProjectionThemeColor(1, 0), 0xffe6be00u);
    CHECK_EQ(EtmProjectionThemeColor(2, 1), 0xffd88000u);
    CHECK_EQ(EtmProjectionThemeColor(2, 0), 0xff1e5affu);
}

int main() {
    RUN_TEST(test_power_decoders);
    RUN_TEST(test_appconnect_pss_decoder);
    RUN_TEST(test_car_headline);
    RUN_TEST(test_car_adaptation);
    RUN_TEST(test_car_status_lengths);
    RUN_TEST(test_bap_and_audio_decoders);
    RUN_TEST(test_display_page_tables);
    RUN_TEST(test_media_main_page_is_phase2_supported);
    RUN_TEST(test_power_run_boot_order);
    RUN_TEST(test_power_wake_state_cycle_recovers_run);
    RUN_TEST(test_touch_tone_setup_block);
    RUN_TEST(test_setup_edits_and_exlap);
    RUN_TEST(test_factory_reset_commands);
    RUN_TEST(test_setup_newblk_language_decision);
    RUN_TEST(test_setup_read_retry_on_not_ready);
    RUN_TEST(test_setup_read_retry_state_resets);
    RUN_TEST(test_tuner_ps_normalize);
    RUN_TEST(test_amfm_decoders_short_input);
    RUN_TEST(test_amfm_ps_fields);
    RUN_TEST(test_amfm_status_drop_rule);
    RUN_TEST(test_media_decode_bounds_and_ballache);
    RUN_TEST(test_media_subsystem_event_translation);
    RUN_TEST(test_media_audio_channel_device_mapping);
    RUN_TEST(test_actual_media_channel_bookkeeping);
    RUN_TEST(test_media_events_follow_active_audio_source);
    RUN_TEST(test_media_proxy_state_init_and_clear);
    RUN_TEST(test_media_proxy_rx_playtime);
    RUN_TEST(test_media_proxy_rx_modes_and_mount);
    RUN_TEST(test_emergency_call_keeps_media_quiet);
    RUN_TEST(test_media_proxy_rx_device_removed);
    RUN_TEST(test_media_proxy_rx_device_name);
    RUN_TEST(test_media_proxy_rx_names);
    RUN_TEST(test_media_proxy_rx_routing_and_browse);
    RUN_TEST(test_media_proxy_tx_helpers);
    RUN_TEST(test_media_proxy_mount_status);
    RUN_TEST(test_audio_settings);
    RUN_TEST(test_audio_requests);
    RUN_TEST(test_audio_volume_edges);
    RUN_TEST(test_audio_mute_media_reaction);
    RUN_TEST(test_media_popup_key_sets);
    RUN_TEST(test_popup_com_messages);
    RUN_TEST(test_media_error_popup_texts);
    RUN_TEST(test_popup_hard_key_pass_through);
    RUN_TEST(test_mix_repeat_subfolder_replay);
    RUN_TEST(test_climate_decoders_and_safecode);
    RUN_TEST(test_ops_pdc_decoders_and_layout);
    RUN_TEST(test_popup_stack_arbitration);
    RUN_TEST(test_popup_timers_and_hold);
    RUN_TEST(test_popup_standby_wake_and_redim);
    RUN_TEST(test_system_popup_triggers);
    RUN_TEST(test_safecode_lock_gate);
    RUN_TEST(test_car_fpa_tpms_popups);
    RUN_TEST(test_service_etm_diag_proxies);
    RUN_TEST(test_swdl_state_and_bounds);
    RUN_TEST(test_eol_diag_display_test_state);
    RUN_TEST(test_etm_main_version_audio);
    RUN_TEST(test_etm_tuner_range_and_vmf);
    RUN_TEST(test_etm_hw_power_spellers);
    RUN_TEST(test_etm_bt_car_media_data);
    RUN_TEST(test_etm_projection_diag_screens);
    return test_summary();
}
