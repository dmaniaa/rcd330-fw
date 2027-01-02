#include "control_logic/subsystem/bt/bt_state.h"
#include "control_logic/subsystem/display/pop_page_table.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/page/base/vpopupmanager.h"

#include "tests/test_runner.h"
#include <string.h>

namespace {

void test_language_name() {
    const char* names[] = {"VW Radio", "VW Radio", "Rádio VW", "Устp. VW", "VW Radio"};
    for (int i = 0; i < 5; ++i) {
        CHECK(BtDefaultRadioName(i, 0) == names[i]);
        CHECK(BtDefaultRadioName(i, 1) == "Skoda Radio");
        CHECK(BtDefaultRadioName(i, 2) == names[i]);
        uint8_t expected[133] = {0x22, 0x3e, 0, 129, 128};
        memcpy(expected + 5, names[i], strlen(names[i]));
        const BtCommand cmd = BtLanguageNameCommand(names[(i + 1) % 5], i);
        CHECK(cmd.size() == sizeof(expected) && !memcmp(&cmd[0], expected, sizeof(expected)));
    }
    CHECK(BtLanguageNameCommand("", 0).empty());
    CHECK(BtLanguageNameCommand("My car", 2).empty());
    CHECK(BtLanguageNameCommand("VW Radio", 5).empty());
}

void test_boot_and_discovery() {
    BtState state;
    const uint8_t zero[] = {0, 0, 0, 0};
    const uint8_t one[] = {1, 0, 0, 0};
    CHECK(!state.powered && !state.ready);
    CHECK(!state.Apply(0x20, 0x16, 0, 0));
    CHECK(!state.Apply(0x19, 0x16, zero, sizeof(zero)));
    CHECK(state.Apply(0x20, 0x16, zero, sizeof(zero)) && state.powered);
    CHECK(!state.Apply(0x20, 0x16, zero, sizeof(zero)));
    CHECK(state.Apply(0x1f, 0x3e, zero, sizeof(zero)) && state.ready);
    CHECK(state.Apply(0x27, 8, zero, sizeof(zero)) && state.searching);
    CHECK(state.Apply(0x26, 3, zero, sizeof(zero)) && !state.searching && state.pairing);
    CHECK(!state.Apply(0x27, 3, 0, 0) && state.pairing);
    CHECK(state.Apply(0x26, 3, one, sizeof(one)) && state.searching && !state.pairing);
    CHECK(state.Apply(0x27, 7, zero, sizeof(zero)) && !state.searching);
    CHECK(state.Apply(0x20, 0x15, zero, sizeof(zero)) && !state.powered);
}

void test_discovery_results_preserve_search_index() {
    BtState state;
    uint8_t result[0x90] = {};
    result[0] = 0x0a;
    result[2] = 7;
    result[4] = 0x30;
    result[0xf] = 4;
    memcpy(result + 0x10, "Test", 4);
    CHECK(!state.Apply(0x20, 2, result, sizeof(result) - 1));
    CHECK(state.Apply(0x20, 2, result, sizeof(result)));
    CHECK(state.discovered.size() == 1 && state.discovered[0].id == 7);
    CHECK(state.discovered[0].name == "Test" && state.discovered[0].address[0] == 0x30);
    CHECK(!state.Apply(0x1f, 2, result, sizeof(result)));
    result[2] = 30;
    CHECK(!state.Apply(0x1f, 2, result, sizeof(result)));
}

void test_paired_devices_keep_wire_id_and_address() {
    BtState state;
    uint8_t paired[0x62c] = {};
    paired[0] = 17;
    paired[4] = 0x12;
    paired[6] = 0x34;
    paired[8] = 0x56;
    paired[0xc] = 5;
    memcpy(paired + 0xd, "Phone", 5);
    paired[0x8e] = 0x0a;
    paired[0x13c] = 17;  // duplicate ID
    paired[0x278] = 42;
    paired[0x278 + 0xc] = 3;
    memcpy(paired + 0x278 + 0xd, "HFP", 3);
    paired[0x278 + 0x8e] = 2;

    CHECK(!state.Apply(0x1f, 6, paired, sizeof(paired) - 1));
    CHECK(state.Apply(0x1f, 6, paired, sizeof(paired)));
    CHECK(state.paired.size() == 2 && state.paired[0].id == 17 && state.paired[1].id == 42);
    CHECK(state.paired[0].name == "Phone" && state.paired[0].services == 0x0a);
    CHECK(state.paired[0].address[0] == 0x12 && state.paired[0].address[2] == 0x34 &&
           state.paired[0].address[4] == 0x56);
    CHECK(!state.Apply(0x1f, 6, paired, sizeof(paired)));
    memset(paired, 0, sizeof(paired));
    CHECK(state.Apply(0x1f, 6, paired, sizeof(paired)) && state.paired.empty());
}

void test_calls_keep_identity_and_clear_on_disconnect() {
    BtState state;
    uint8_t connected[0x8c] = {};
    connected[0] = 0;
    connected[4] = 2;
    connected[6] = 2;
    connected[8] = 17;
    connected[9] = 5;
    memcpy(connected + 10, "Phone", 5);
    CHECK(state.Apply(0x20, 7, connected, sizeof(connected)));

    uint8_t call[0xf8] = {};
    call[1] = 5;
    call[2] = 1;
    call[4] = 7;
    memcpy(call + 5, "5550100", 7);
    call[0x24] = 1;
    call[0x25] = 1;
    call[0x30] = 4;
    memcpy(call + 0x31, "Test", 4);
    CHECK(!state.Apply(0x1f, 9, call, sizeof(call) - 1));
    CHECK(state.Apply(0x1f, 9, call, sizeof(call)));
    CHECK(state.call_count == 1 && state.calls[0].mode == 1);
    CHECK(state.IncomingCall() == &state.calls[0]);
    CHECK(state.calls[0].name == "Test" && state.calls[0].number == "5550100");
    CHECK(!state.Apply(0x1f, 9, call, sizeof(call)));
    const uint8_t elapsed[] = {1, 0x2c, 1, 0};
    CHECK(state.Apply(0x1f, 10, elapsed, sizeof(elapsed)) && state.calls[0].seconds == 300);
    call[1] = 2;
    CHECK(state.Apply(0x1f, 9, call, sizeof(call)));
    CHECK(state.CurrentCall() == &state.calls[0] && !state.IncomingCall());
    call[1] = 5;
    call[0x24] = 3;
    call[0x25] = 3;
    CHECK(state.Apply(0x1f, 9, call, sizeof(call)) && state.IncomingCall());
    call[1] = 1;
    call[0x24] = 1;
    call[0x25] = 2;
    CHECK(state.Apply(0x1f, 9, call, sizeof(call)) && !state.IncomingCall());
    connected[8] = 0;  // no remaining profiles
    connected[10] = 17;
    connected[1] = 1; // failed disconnect, LE32 result
    CHECK(!state.Apply(0x1f, 8, connected, sizeof(connected)) && state.CurrentCall());
    connected[1] = 0;
    CHECK(state.Apply(0x1f, 8, connected, sizeof(connected)));
    CHECK(state.call_count == 0 && state.calls[0].number.empty() && !state.IncomingCall());
    CHECK(!state.Apply(0x1f, 9, call, sizeof(call)));  // late cancelled session
    CHECK(!state.Apply(0x1f, 10, elapsed, sizeof(elapsed)));
}

void test_metadata_fields_and_stream_status() {
    BtState state;
    uint8_t metadata[0xf3] = {5, 'T', 'r', 'a', 'c', 'k'};
    metadata[0x51] = 3;
    memcpy(metadata + 0x52, "CD1", 3);
    metadata[0xa2] = 6;
    memcpy(metadata + 0xa3, "Artist", 6);
    CHECK(!state.Apply(0x20, 0x0b, metadata, sizeof(metadata) - 1));
    CHECK(state.Apply(0x20, 0x0b, metadata, sizeof(metadata)));
    CHECK(state.title == "Track" && state.artist == "CD1" && state.album == "Artist");
    CHECK(!state.Apply(0x20, 0x0b, metadata, sizeof(metadata)));
    const uint8_t playing[] = {1, 0, 0, 0};
    CHECK(state.Apply(0x20, 0x74, playing, sizeof(playing)) && state.streaming);
    CHECK(!state.player_ready && state.player_flags == 0);
    CHECK(state.IsPlaying());
    CHECK(!state.Apply(0x20, 0x72, playing, sizeof(playing)) && !state.player_ready);
    CHECK(state.Apply(0x20, 0x72, 0, 0) && state.player_ready);
    const uint8_t seeking[] = {0x81};
    CHECK(state.Apply(0x1f, 0x0d, seeking, sizeof(seeking)) && state.player_flags == 0x81);
    const uint8_t paused[] = {0};
    CHECK(state.Apply(0x20, 0x0d, paused, sizeof(paused)) && !state.IsPlaying());
    const uint8_t uid[] = {1, 0, 0, 0, 0, 0, 0, 1};
    CHECK(state.Apply(0x20, 0x52, uid, sizeof(uid)) && state.title.empty());
    CHECK(state.Apply(0x20, 0x0b, metadata, sizeof(metadata)));
    CHECK(!state.Apply(0x20, 0x52, uid, sizeof(uid)) && state.title == "Track");
}

void test_contacts_validate_counts_before_updating() {
    BtState state;
    uint8_t contacts[0xc84] = {0, 1};
    contacts[4] = 0x34;
    contacts[5] = 0x12;
    memcpy(contacts + 6, "Ada", 3);
    contacts[4 + 0xc5] = 1;
    contacts[4 + 0xc8] = 2;
    memcpy(contacts + 4 + 0xd0, "5550101", 7);
    CHECK(state.Apply(0x1f, 0x20, contacts, sizeof(contacts)));
    CHECK(state.contacts.size() == 1 && state.contacts[0].index == 0x1234);
    CHECK(state.contacts[0].name == "Ada" && state.contacts[0].numbers[0] == "5550101");
    contacts[1] = 9;
    CHECK(!state.Apply(0x1f, 0x20, contacts, sizeof(contacts)));
    CHECK(state.contacts.size() == 1);
    contacts[1] = 0;
    CHECK(state.Apply(0x1f, 0x20, contacts, sizeof(contacts)) && state.contacts.empty());
}

template <size_t n>
void expect(const BtCommand& cmd, const uint8_t (&expected)[n]) {
    CHECK(cmd.size() == n && memcmp(&cmd[0], expected, n) == 0);
}

void test_phone_profile_records_and_commands() {
    BtState state;
    uint8_t connected[0x8c] = {};
    connected[4] = kBtProfileHfp;
    connected[6] = kBtProfileHfp;
    connected[8] = 17;
    CHECK(state.Apply(0x1f, 7, connected, sizeof(connected)));

    uint8_t favorites[0x2b0] = {};
    uint8_t* slot = favorites + 0xac;
    slot[0] = 1;
    slot[1] = 2;
    memcpy(slot + 2, "Ada", 3);
    memcpy(slot + 0x43, "Lovelace", 8);
    memcpy(slot + 0x8c, "5551234", 7);
    const uint8_t last_name_first = 1;
    CHECK(state.Apply(0x1f, 0x38, &last_name_first, 1));
    CHECK(!state.Apply(0x1f, 0x3a, favorites, sizeof(favorites) - 1));
    CHECK(state.Apply(0x1f, 0x3a, favorites, sizeof(favorites)));
    CHECK(state.favorites.size() == 1 && state.favorites[0].index == 2);
    CHECK(state.favorites[0].name == "Lovelace Ada" && state.favorites[0].numbers[0] == "5551234");
    CHECK(!state.Apply(0x1f, 0x3a, favorites, sizeof(favorites)));

    uint8_t profiles[0x2d4] = {};
    profiles[0] = 6;
    CHECK(!state.Apply(0x1f, 0x3b, profiles, sizeof(profiles)));
    profiles[0] = 1;
    profiles[4] = 0x78;
    profiles[5] = 0x56;
    profiles[6] = 0x34;
    profiles[7] = 0x12;
    memset(profiles + 8, 'x', 129);
    CHECK(!state.Apply(0x1f, 0x3b, profiles, sizeof(profiles) - 1));
    CHECK(state.Apply(0x1f, 0x3b, profiles, sizeof(profiles)));
    CHECK(state.other_profiles.size() == 1 && state.other_profiles[0].id == 0x12345678);
    CHECK(state.other_profiles[0].name.size() == 129);
    CHECK(!state.Apply(0x1f, 0x3b, profiles, sizeof(profiles)));
    const uint8_t remove_profile[] = {0x22, 0x3a, 0, 4, 0x78, 0x56, 0x34, 0x12};
    expect(BtDeleteProfileCommand(state.other_profiles[0].id), remove_profile);
    CHECK(BtDeleteProfileCommand(0).empty());
    profiles[0] = 2;
    memcpy(profiles + 4 + 0x90, profiles + 4, 0x90);
    CHECK(!state.Apply(0x1f, 0x3b, profiles, sizeof(profiles)) && state.other_profiles.size() == 1);
    profiles[0] = 0;
    CHECK(state.Apply(0x1f, 0x3b, profiles, sizeof(profiles)) && state.other_profiles.empty());
    profiles[0] = 1;
    CHECK(state.Apply(0x1f, 0x3b, profiles, sizeof(profiles)));
    const uint8_t add_favorite[] = {0x22, 0x43, 0, 9, 2, 3, 'A', 'd', 'a', 0, 0, 1, '5'};
    expect(BtAddFavoriteCommand(2, "Ada", "5"), add_favorite);
    CHECK(BtAddFavoriteCommand(0, "Ada", "5").empty());
    CHECK(BtAddFavoriteCommand(2, std::string(65, 'A'), "5").empty());
    CHECK(BtAddFavoriteCommand(2, "Ada", std::string(31, '5')).empty());
    CHECK(BtAddFavoriteCommand(2, "Ada", "").empty());

    uint8_t disconnected[0x8c] = {};
    disconnected[10] = 17;
    CHECK(state.Apply(0x1f, 8, disconnected, sizeof(disconnected)));
    CHECK(state.favorites.empty() && state.other_profiles.empty());
    CHECK(!state.Apply(0x1f, 0x3a, favorites, sizeof(favorites)));
    CHECK(!state.Apply(0x1f, 0x3b, profiles, sizeof(profiles)));
}

void test_steering_call_commands() {
    const uint8_t accept[] = {0x22, 0x0d, 0, 0};
    const uint8_t reject[] = {0x22, 0x0e, 0, 0};
    const uint8_t hangup[] = {0x22, 0x0c, 0, 0};
    const uint8_t transfer_to_phone[] = {0x22, 0x11, 0, 1, 1};
    const uint8_t transfer_to_radio[] = {0x22, 0x11, 0, 1, 0};
    expect(BtSteeringCallCommand(0x5e, 5, false), accept);
    expect(BtSteeringCallCommand(0x9e, 5, false), reject);
    expect(BtSteeringCallCommand(0x5e, 2, false), hangup);
    expect(BtSteeringCallCommand(0x9e, 1, false), transfer_to_phone);
    expect(BtSteeringCallCommand(0x9e, 2, true), transfer_to_radio);
    CHECK(BtSteeringCallCommand(0x5e, 0, false).empty());
    const uint8_t hold_and_answer[] = {0x22, 0x2a, 0, 0};
    const uint8_t reject_waiting[] = {0x22, 0x2b, 0, 0};
    expect(BtIncomingCallCommand(5, true), accept);
    expect(BtIncomingCallCommand(5, false), reject);
    expect(BtIncomingCallCommand(6, true), hold_and_answer);
    expect(BtIncomingCallCommand(6, false), reject_waiting);
    CHECK(BtIncomingCallCommand(1, true).empty());
}

void test_command_bytes() {
    const uint8_t dial[] = {0x22, 0x0a, 0, 6, 5, '+', '1', '2', '3', '4'};
    expect(BtDialCommand("+1234"), dial);
    CHECK(BtDialCommand("").empty() && BtDialCommand("hello").empty());
    CHECK(BtDialCommand(std::string(41, '1')).empty());
    const uint8_t answer[] = {0x22, 0x0d, 0, 0};
    expect(BtMakeCommand(0x0d), answer);
    const uint8_t power_on[] = {0x22, 1, 0, 1, 0};
    expect(BtPowerCommand(true), power_on);
    const uint8_t power_off[] = {0x22, 2, 0, 1, 0};
    expect(BtPowerCommand(false), power_off);
    const uint8_t connect[] = {0x22, 8, 0, 12, 0, 4, 0, 0x0a, 2, 1, 3, 0, 6, 5, 4, 0};
    BtDevice device;
    const uint8_t mac[] = {2, 1, 3, 0, 6, 5, 4, 0};
    memcpy(device.address, mac, sizeof(mac));
    device.services = 0x0a;
    expect(BtConnectCommand(device, 4), connect);
    const uint8_t contacts[] = {0x22, 0x28, 0, 5, 1, 2, 1, 5, 0};
    expect(BtContactsCommand(0x102, 0x105, 0), contacts);
    const uint8_t recent[] = {0x22, 0x27, 0, 3, 1, 0, 3};
    expect(BtHistoryCommand(1, 0, 3), recent);
    const uint8_t shuffle[] = {0x22, 0x22, 0, 2, 3, 2};
    expect(BtPlayerModeCommand(3, 2), shuffle);
    expect(BtCyclePlayerMode(3, 2, 0x02), shuffle);
    CHECK(BtCyclePlayerMode(3, 0, 0x08).empty());
}

void test_bt_popup_manager() {
    // 1. startBTToggleEngine decision branches (0x001ffff4):
    // Searching -> push screen 0x8e; ACC off -> show pop 0x51; BT off & ACC on -> enable engine.
    CHECK(BtDecideToggleEngine(true, true, false) == kBtTogglePushSearchCancel);
    CHECK(BtDecideToggleEngine(false, false, false) == kBtToggleShowIgnitionOff);
    CHECK(BtDecideToggleEngine(false, true, true) == kBtToggleNoOp);
    CHECK(BtDecideToggleEngine(false, true, false) == kBtToggleProceedEnable);

    // 2. startBTEnableEngine decision branches (0x001fff50):
    // BT on + HFP not connected -> show wait pop 0x59 & power off.
    // BT on + HFP connected -> show disable-engine confirm pop 0x5d.
    // BT off + CarPlay active (region 1 or 2) -> show pop 0xa1.
    // BT off + no CarPlay -> show wait pop 0x59 & power on.
    CHECK(BtDecideEnableEngine(true, false, 1, false) == kBtEnableShowWaitAndPowerOff);
    CHECK(BtDecideEnableEngine(true, true, 1, false) == kBtEnableShowDisableConfirm);
    CHECK(BtDecideEnableEngine(false, false, 1, true) == kBtEnableShowCarPlayBlock);
    CHECK(BtDecideEnableEngine(false, false, 2, true) == kBtEnableShowCarPlayBlock);
    CHECK(BtDecideEnableEngine(false, false, 3, true) == kBtEnableShowWaitAndPowerOn);
    CHECK(BtDecideEnableEngine(false, false, 2, false) == kBtEnableShowWaitAndPowerOn);

    // 3. startBTConnect decision branches (0x002000d8):
    // Non-zero blocked flag -> no-op.
    // 'j' (Phone/HFP): HFP disconnected -> direct connect (profile 2);
    //   HFP connected on same device -> no-op; HFP connected on different device -> overwrite confirm (0x49).
    // 'P' (Media/A2DP): A2DP disconnected -> direct connect (profile 4);
    //   A2DP connected on same device -> no-op; A2DP connected on different device -> overwrite confirm (0x49).
    CHECK(BtDecideConnect(true, 'j', false, false) == kBtConnectNoOp);
    CHECK(BtDecideConnect(false, 'j', false, false) == kBtConnectDirectHfp);
    CHECK(BtDecideConnect(false, 'j', true, true) == kBtConnectNoOp);
    CHECK(BtDecideConnect(false, 'j', true, false) == kBtConnectConfirmOverwriteHfp);
    CHECK(BtDecideConnect(false, 'P', false, false) == kBtConnectDirectA2dp);
    CHECK(BtDecideConnect(false, 'P', true, true) == kBtConnectNoOp);
    CHECK(BtDecideConnect(false, 'P', true, false) == kBtConnectConfirmOverwriteA2dp);
    CHECK(BtDecideConnect(false, 'X', false, false) == kBtConnectNoOp);

    // 4. startBTBondingCarIsDrivingNotOKay decision branches (0x002005d8):
    // PQ (platform 1): speed > 599 -> driving warning (pop 0x31).
    // MQB (platform 2): threshold 0xfe or speed >= threshold*100 (and threshold != 0xff) -> pop 0x31.
    // Otherwise: pin required -> push screen 0x5b (closing 0x57 if shown); pin not required -> no-op.
    CHECK(BtDecideDrivingBonding(1, 0xff, 600, true) == kBtDrivingShowWarning);
    CHECK(BtDecideDrivingBonding(1, 0xff, 599, true) == kBtDrivingPushPinEntry);
    CHECK(BtDecideDrivingBonding(2, 0xfe, 0, true) == kBtDrivingShowWarning);
    CHECK(BtDecideDrivingBonding(2, 10, 1000, true) == kBtDrivingShowWarning);
    CHECK(BtDecideDrivingBonding(2, 10, 999, true) == kBtDrivingPushPinEntry);
    CHECK(BtDecideDrivingBonding(2, 0xff, 5000, true) == kBtDrivingPushPinEntry);
    CHECK(BtDecideDrivingBonding(2, 10, 0, false) == kBtDrivingNoOp);

    // 5. SSP passkey confirmation/rejection commands (0x75 / 0x76 -> 0x22:0x1a / 0x22:0x1b),
    // delete-paired-device confirmation commands (0xa7 / 0xa8 -> OnBTReqDeletedDeviceListCmd 0x22:0x10),
    // service-request cancel (0xd4 -> OnBTCancelGetRemoteSDPCmd 0x22:0x47),
    // and profile disconnect (0xae / 0xbc -> OnBTDisConnectCmd 0x22:0x09).
    const uint8_t ssp_accept[] = {0x22, 0x1a, 0, 0};
    const uint8_t ssp_reject[] = {0x22, 0x1b, 0, 0};
    expect(BtMakeCommand(0x1a), ssp_accept);
    expect(BtMakeCommand(0x1b), ssp_reject);
    const uint8_t del_one_id = 17;
    const uint8_t del_one[] = {0x22, 0x10, 0, 1, 17};
    expect(BtMakeCommand(0x10, &del_one_id, 1), del_one);
    const uint8_t del_all_id = 0x55;
    const uint8_t del_all[] = {0x22, 0x10, 0, 1, 0x55};
    expect(BtMakeCommand(0x10, &del_all_id, 1), del_all);
    const uint8_t sdp_addr[8] = {0x11, 0x22, 0x33, 0x00, 0x44, 0x55, 0x66, 0x00};
    const uint8_t cancel_sdp[] = {0x22, 0x47, 0, 8, 0x11, 0x22, 0x33, 0x00, 0x44, 0x55, 0x66, 0x00};
    expect(BtMakeCommand(0x47, sdp_addr, sizeof(sdp_addr)), cancel_sdp);
    const uint8_t disc_payload[4] = {17, 0, 2, 0};
    const uint8_t disc_cmd[] = {0x22, 0x09, 0, 4, 17, 0, 2, 0};
    expect(BtMakeCommand(0x09, disc_payload, sizeof(disc_payload)), disc_cmd);

    // 6. Progress spinner state transitions (0xd2 / 0xd3):
    // SSP user confirm request (0x1f:0x05) sets passkey + remote device;
    // pair status (0x1f:0x3c) records pairing_result for auto-dismiss.
    BtState st;
    uint8_t ssp[0x90] = {};
    ssp[0] = 0x40; ssp[1] = 0xe2; ssp[2] = 0x01; ssp[3] = 0x00; // 123456
    ssp[0x0c] = 5;
    memcpy(ssp + 0x0d, "Phone", 5);
    CHECK(st.Apply(0x1f, 5, ssp, sizeof(ssp)));
    CHECK(st.passkey == 123456 && st.remote_device.name == "Phone");
    uint8_t pair_ok[0x90] = {};
    pair_ok[0] = 0; // success
    CHECK(st.Apply(0x1f, 0x3c, pair_ok, sizeof(pair_ok)));
    CHECK(st.pairing_result == 0);
}

void test_bt_alert_popups() {
    // 1. All 19 BT alert/error screens must be registered in kPhase2PageScreens.
    const uint8_t kAlertScreens[19] = {
        0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c,
        0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e
    };
    for (unsigned i = 0; i < sizeof(kAlertScreens); ++i) {
        CHECK(ScreenHasPhase2Page(kAlertScreens[i]));
    }

    // 2. Verify exact stock popup priorities (90 for 0x32..0x35; 100 for the rest).
    CHECK(PopPagePriority(0x32) == 90);
    CHECK(PopPagePriority(0x33) == 90);
    CHECK(PopPagePriority(0x34) == 90);
    CHECK(PopPagePriority(0x35) == 90);
    const uint32_t kPrio100Pops[] = {
        0x31, 0x36, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x5a, 0x5c, 0x8c
    };
    for (unsigned i = 0; i < sizeof(kPrio100Pops) / sizeof(kPrio100Pops[0]); ++i) {
        CHECK(PopPagePriority(kPrio100Pops[i]) == 100);
    }

    // 3. Verify BT error/abort/disconnect/engine/service/A2DP VMF notifications map to exact stock popup IDs
    //    and extract device-name placeholders.
    std::string dev_name;

    // 0x1f:0x2b connect fail -> pop 0x32 (scr 0x82) + device name at +2 (len at +1).
    uint8_t conn_fail[16] = {1, 9};
    memcpy(conn_fail + 2, "TestPhone", 9);
    CHECK(BtAlertPopupForVmf(0x1f, 0x2b, conn_fail, sizeof(conn_fail), false, false, false, &dev_name) == 0x32);
    CHECK(dev_name == "TestPhone");

    // 0x1f:0x3c pair status error=4 -> pop 0x33 (scr 0x83); error=0x0e timeout -> pop 0x35 (scr 0x85).
    uint8_t pair_err[0x90] = {};
    pair_err[0] = 4;
    pair_err[0x0d] = 5;
    memcpy(pair_err + 0x0e, "Pixel", 5);
    CHECK(BtAlertPopupForVmf(0x1f, 0x3c, pair_err, sizeof(pair_err), false, false, false, &dev_name) == 0x33);
    CHECK(dev_name == "Pixel");
    pair_err[0] = 0x0e;
    CHECK(BtAlertPopupForVmf(0x1f, 0x3c, pair_err, sizeof(pair_err), false, false, false, &dev_name) == 0x35);
    CHECK(dev_name == "Pixel");
    pair_err[0] = 0;
    CHECK(BtAlertPopupForVmf(0x1f, 0x3c, pair_err, sizeof(pair_err), false, false, false, &dev_name) == 0);

    // 0x1f:0x3d remote service procedure error (mode=0, status!=0 && status!=0x0b) -> pop 0x36 (scr 0x86).
    uint8_t serv_err[0x94] = {};
    serv_err[0] = 1;
    serv_err[4] = 0;
    serv_err[0x10] = 6;
    memcpy(serv_err + 0x11, "iPhone", 6);
    CHECK(BtAlertPopupForVmf(0x1f, 0x3d, serv_err, sizeof(serv_err), false, false, false, &dev_name) == 0x36);
    CHECK(dev_name == "iPhone");
    serv_err[0] = 0x0b;
    CHECK(BtAlertPopupForVmf(0x1f, 0x3d, serv_err, sizeof(serv_err), false, false, false, &dev_name) == 0);

    // 0x1f:0x08 disconnect failed (result!=0, profile & 0x0a != 0) -> pop 0x40 (scr 0x8c).
    uint8_t disc_fail[0x8c] = {};
    disc_fail[0] = 1;
    disc_fail[6] = 2; // HFP
    disc_fail[0x0b] = 4;
    memcpy(disc_fail + 0x0c, "Moto", 4);
    CHECK(BtAlertPopupForVmf(0x1f, 0x08, disc_fail, sizeof(disc_fail), false, false, false, &dev_name) == 0x40);
    CHECK(dev_name == "Moto");
    disc_fail[0] = 0;
    CHECK(BtAlertPopupForVmf(0x1f, 0x08, disc_fail, sizeof(disc_fail), false, false, false, &dev_name) == 0);

    // 0x1f:0x13 BT off status fail (wait 0x59 shown, data[0]==1||3) -> pop 0x3d (scr 0x9b).
    const uint8_t err1[4] = {1, 0, 0, 0};
    const uint8_t err3[4] = {3, 0, 0, 0};
    CHECK(BtAlertPopupForVmf(0x1f, 0x13, err1, sizeof(err1), true, false, false, &dev_name) == 0x3d);
    CHECK(BtAlertPopupForVmf(0x1f, 0x13, err3, sizeof(err3), true, false, false, &dev_name) == 0x3d);
    CHECK(BtAlertPopupForVmf(0x1f, 0x13, err1, sizeof(err1), false, false, false, &dev_name) == 0);

    // 0x1f:0x14 BT on status fail (wait 0x59 shown, data[0]==1||3) -> pop 0x5c (scr 0x9c).
    CHECK(BtAlertPopupForVmf(0x1f, 0x14, err1, sizeof(err1), true, false, false, &dev_name) == 0x5c);
    CHECK(BtAlertPopupForVmf(0x1f, 0x14, err3, sizeof(err3), true, false, false, &dev_name) == 0x5c);

    // 0x1f:0x3e A2DP not enabled (wait 0x59 shown, data[0]==1 && data[1]==0) -> pop 0x8c (scr 0x80).
    const uint8_t a2dp_off[2] = {1, 0};
    CHECK(BtAlertPopupForVmf(0x1f, 0x3e, a2dp_off, sizeof(a2dp_off), true, false, false, &dev_name) == 0x8c);
    CHECK(BtAlertPopupForVmf(0x1f, 0x3e, a2dp_off, sizeof(a2dp_off), false, false, false, &dev_name) == 0);

    // 0x1f:0x2d connect procedure: data[0]==1 starts connect (no alert); data[0]==0 with user abort -> pop 0x3b (scr 0x9a).
    const uint8_t conn_start[6] = {1, 0, 2, 0, 0, 0};
    const uint8_t abort_buf[4] = {0, 0, 0, 0};
    CHECK(BtAlertPopupForVmf(0x1f, 0x2d, conn_start, sizeof(conn_start), false, true, true, &dev_name) == 0);
    CHECK(BtAlertPopupForVmf(0x1f, 0x2d, abort_buf, sizeof(abort_buf), false, true, true, &dev_name) == 0x3b);
    CHECK(BtAlertPopupForVmf(0x1f, 0x2d, abort_buf, sizeof(abort_buf), false, true, false, &dev_name) == 0);

    // 0x1f:0x4b remote service status: st==4 or (st==0 && (service & 6)==0) -> pop 0x36 (scr 0x86).
    const uint8_t sdp_err4[6] = {4, 0, 0, 0, 2, 0};
    const uint8_t sdp_nosvc[6] = {0, 0, 0, 0, 0, 0};
    const uint8_t sdp_ok[6] = {0, 0, 0, 0, 2, 0};
    CHECK(BtAlertPopupForVmf(0x1f, 0x4b, sdp_err4, sizeof(sdp_err4), false, false, false, &dev_name) == 0x36);
    CHECK(BtAlertPopupForVmf(0x1f, 0x4b, sdp_nosvc, sizeof(sdp_nosvc), false, false, false, &dev_name) == 0x36);
    CHECK(BtAlertPopupForVmf(0x1f, 0x4b, sdp_ok, sizeof(sdp_ok), false, false, false, &dev_name) == 0);

    // 4. Verify PopStack priority arbitration & OK dismissal: prio 90 (0x32) stacks above prio 100 (0x36).
    PopStack stack;
    PopStackInit(&stack);
    PopArbitrateResult r1 = PopStackArbitrateShow(&stack, 0x36);
    CHECK(r1.inserted && PopStackTop(stack) == 0x36);
    PopArbitrateResult r2 = PopStackArbitrateShow(&stack, 0x32);
    CHECK(r2.inserted && PopStackState(stack, 0x32) == 1 && PopStackState(stack, 0x36) == 1);
    CHECK(PopStackClose(&stack, 0x32) == -1 && PopStackTop(stack) == 0x36);
    CHECK(PopStackClose(&stack, 0x36) == -1 && PopStackTop(stack) == VPopPage::kCount);
}

void test_phone_info_voice_popups() {
    // 1. All 14 Phone, Info & Voice Dial popup screens must be registered in kPhase2PageScreens.
    const uint8_t kScreens[14] = {
        0x90, 0x91, 0xb7, 0xb8, 0xba, 0xbb, 0xc0, 0xc1, 0xc2, 0xc3, 0xc5, 0xc6, 0xc7, 0xdc
    };
    for (unsigned i = 0; i < sizeof(kScreens); ++i) {
        CHECK(ScreenHasPhase2Page(kScreens[i]));
    }

    // 2. Verify stock popup table attributes for all 14 popup slots.
    // "Do not forget your phone" (0x2a -> 0xdc): prio 90, wake 1, auto_ms 10000.
    CHECK(PopPagePriority(0x2a) == 90);
    CHECK(PopPageWakeOnStandby(0x2a));
    CHECK(PopPageAutoCloseMs(0x2a) == 10000);
    // Phone battery warning (0x4e -> 0xc0), service connection lost (0x52 -> 0xc3): prio 90.
    CHECK(PopPagePriority(0x4e) == 90 && PopPageAutoCloseMs(0x4e) == 0);
    CHECK(PopPagePriority(0x52) == 90 && PopPageAutoCloseMs(0x52) == 5000);
    // Contacts available (0x50 -> 0xc1), contacts incomplete (0x5b -> 0xc2), user connect (0x30 -> 0xc5).
    CHECK(PopPagePriority(0x50) == 100 && PopPageAutoCloseMs(0x50) == 5000 && PopPageHoldMs(0x50) == 2000);
    CHECK(PopPagePriority(0x5b) == 100 && PopPageAutoCloseMs(0x5b) == 5000 && PopPageHoldMs(0x5b) == 2000);
    CHECK(PopPagePriority(0x30) == 100 && PopPageAutoCloseMs(0x30) == 5000 && PopPageHoldMs(0x30) == 2000);
    // Voice dial error (0xa7 -> 0xc6), voice dial not supported (0x8a -> 0xc7): prio 100, auto_ms 2000.
    CHECK(PopPagePriority(0xa7) == 100 && PopPageAutoCloseMs(0xa7) == 2000);
    CHECK(PopPagePriority(0x8a) == 100 && PopPageAutoCloseMs(0x8a) == 2000);
    // Dial failed (0x27), no line (0x28), favorite/profile delete confirmations (0x2b..0x2e): prio 100.
    const uint32_t kConfirmPops[6] = {0x27, 0x28, 0x2b, 0x2c, 0x2d, 0x2e};
    for (unsigned i = 0; i < 6; ++i) {
        CHECK(PopPagePriority(kConfirmPops[i]) == 100);
    }

    // 3. "Do not forget your phone" (0x2a) wakes display in STANDBY (power_state = 2, hmi_run = 0).
    PopCheckShowInput standby_in = {0x2a, 2, 0, 0, 1, 1};
    CHECK(PopCheckShow(standby_in, 0));
    PopStack stack;
    PopStackInit(&stack);
    CHECK(PopStackArbitrateShow(&stack, 0x2a).inserted);
    CHECK(PopStackHasActiveWake(stack));
    CHECK(PopStackClose(&stack, 0x2a) == -1 && !PopStackHasActiveWake(stack));

    // 4. BtState tracks VR availability (0x1f:0x2a) and dial/delete commands match stock wire format.
    BtState st;
    CHECK(!st.voice_available);
    const uint8_t vr_on[1] = {1};
    const uint8_t vr_off[1] = {0};
    CHECK(st.Apply(0x1f, 0x2a, vr_on, sizeof(vr_on)) && st.voice_available);
    CHECK(st.Apply(0x1f, 0x2a, vr_off, sizeof(vr_off)) && !st.voice_available);

    // 5. Delete favorite / profile VMF commands (0x22:0x38, 0x39, 0x3a, 0x3b) & VR commands (0x25, 0x4d).
    const uint8_t del_fav_slot = 2;
    const uint8_t del_fav_one[] = {0x22, 0x38, 0, 1, 2};
    const uint8_t del_fav_all[] = {0x22, 0x39, 0, 0};
    const uint8_t del_prof_all[] = {0x22, 0x3b, 0, 0};
    const uint8_t vr_req[] = {0x22, 0x25, 0, 0};
    const uint8_t vr_deact[] = {0x22, 0x4d, 0, 0};
    expect(BtMakeCommand(0x38, &del_fav_slot, 1), del_fav_one);
    expect(BtMakeCommand(0x39), del_fav_all);
    expect(BtMakeCommand(0x3b), del_prof_all);
    expect(BtMakeCommand(0x25), vr_req);
    expect(BtMakeCommand(0x4d), vr_deact);
}

void test_etm_bt_car_media_data() {
    // 1. Inquiry entry MAC formatting (0x00232b3c / 0x002355d4).
    uint8_t entry[0x90];
    memset(entry, 0, sizeof(entry));
    entry[4] = 0x22;
    entry[5] = 0x11;
    entry[6] = 0x33;
    entry[8] = 0x66;
    entry[9] = 0x55;
    entry[10] = 0x44;
    char mac[20] = {};
    EtmFormatBtMac(entry, mac);
    CHECK(strcmp(mac, "11:22:33:44:55:66") == 0);

    // 2. Device label falls back to formatted MAC when name is empty.
    char label[128] = {};
    EtmFormatBtDeviceLabel(entry, label);
    CHECK(strcmp(label, "11:22:33:44:55:66") == 0);
    strcpy(reinterpret_cast<char*>(entry + 0x10), "TestPhone");
    EtmFormatBtDeviceLabel(entry, label);
    CHECK(strcmp(label, "TestPhone") == 0);

    // 3. BT error log label & timestamp formatting (0x00230e0c).
    CHECK(strcmp(EtmBtErrorLabel(1, 3), "CFM ERROR") == 0);
    CHECK(strcmp(EtmBtErrorLabel(0, 0), "INIT ERROR") == 0);
    CHECK(strcmp(EtmBtErrorLabel(0, 1), "SET HFP FAILED") == 0);
    CHECK(strcmp(EtmBtErrorLabel(0, 2), "SET AVP FAILED") == 0);
    CHECK(strcmp(EtmBtErrorLabel(0, 3), "SET SPP FAILED") == 0);
    CHECK(strcmp(EtmBtErrorLabel(0, 4), "SET DUN FAILED") == 0);
    CHECK(strcmp(EtmBtErrorLabel(0, 5), "SET MODE FAILED") == 0);
    CHECK(strcmp(EtmBtErrorLabel(0, 9), "") == 0);

    const uint8_t today[3] = {26, 12, 29};
    char ts[24] = {};
    EtmFormatBtErrorTimestamp(today, "20261229143509", ts);
    CHECK(strcmp(ts, "14:35:09") == 0);
    EtmFormatBtErrorTimestamp(today, "20250107143509", ts);
    CHECK(strcmp(ts, "2025/01/07") == 0);
    const uint8_t unset_date[3] = {0, 0, 0};
    EtmFormatBtErrorTimestamp(unset_date, "20261229143509", ts);
    CHECK(strcmp(ts, "2026/12/29") == 0);

    // 4. Telephone status (stock typo "Not Connnected" preserved), operator & Call 1 (0x0022ce84).
    CHECK(strcmp(EtmBtTelStatus(false, false, false), "Not Activated") == 0);
    CHECK(strcmp(EtmBtTelStatus(true, false, false), "Activated") == 0);
    CHECK(strcmp(EtmBtTelStatus(true, true, false), "Not Connnected") == 0);
    CHECK(strcmp(EtmBtTelStatus(true, true, true), "Connected") == 0);

    CHECK(strcmp(EtmBtOperatorString(true, 1, "VW-Net"), "Roaming") == 0);
    CHECK(strcmp(EtmBtOperatorString(false, 1, "VW-Net"), "VW-Net") == 0);
    CHECK(strcmp(EtmBtOperatorString(false, 0, "VW-Net"), "Searching") == 0);

    uint8_t call1[0xf8];
    memset(call1, 0, sizeof(call1));
    call1[0] = 1;
    call1[1] = 1;
    strcpy(reinterpret_cast<char*>(call1 + 5), "123456");
    char call_str[128] = {};
    EtmFormatBtCall1(call1, call_str);
    CHECK(strcmp(call_str, "Call 1:Outgoing Active123456") == 0);
    call1[0] = 2;
    call1[1] = 5;
    EtmFormatBtCall1(call1, call_str);
    CHECK(strcmp(call_str, "Call 1:Incoming Incoming123456") == 0);
    call1[0] = 9;
    call1[1] = 7;
    EtmFormatBtCall1(call1, call_str);
    CHECK(strcmp(call_str, "Call 1:Unknown Hold123456") == 0);
}

} // namespace

int main() {
    test_language_name();
    test_boot_and_discovery();
    test_discovery_results_preserve_search_index();
    test_paired_devices_keep_wire_id_and_address();
    test_calls_keep_identity_and_clear_on_disconnect();
    test_metadata_fields_and_stream_status();
    test_contacts_validate_counts_before_updating();
    test_phone_profile_records_and_commands();
    test_command_bytes();
    test_steering_call_commands();
    test_bt_popup_manager();
    test_bt_alert_popups();
    test_phone_info_voice_popups();
    test_etm_bt_car_media_data();
    return test_summary();
}
