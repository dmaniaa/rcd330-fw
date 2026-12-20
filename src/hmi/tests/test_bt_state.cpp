#include "control_logic/subsystem/bt/bt_state.h"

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
    return test_summary();
}
