#include "control_logic/subsystem/bt/bt_browse.h"

#include "tests/test_runner.h"

namespace {

template <size_t N>
bool matches(const BtCommand& command, const uint8_t (&expected)[N]) {
    return command.size() == N && memcmp(command.data(), expected, N) == 0;
}

void test_folder_and_window() {
    BtBrowse browse;
    const uint8_t count[] = {12, 0, 0, 0};
    uint8_t path[0x104] = {2, 0, 5, 0, 'A', 'l', 'b', 'u', 'm'};
    CHECK(browse.Apply(0x20, 0x5b, path, sizeof(path)));
    CHECK(browse.depth == 2 && browse.path == "Album");
    CHECK(browse.Apply(0x1f, 0x2e, count, sizeof(count)));
    CHECK(browse.total == 12 && !browse.Entry(5));

    uint8_t window[0x8ac] = {2};
    memcpy(window + 4, "folder01", 8);
    window[0xe] = 106;
    window[0x10] = 5;
    memcpy(window + 0x12, "Songs", 5);
    window[0x112] = 1;
    window[0x114] = 5;
    memcpy(window + 0x118, "track002", 8);
    window[0x120] = 1;
    window[0x124] = 4;
    memcpy(window + 0x126, "Song", 4);
    window[0x228] = 6;
    window[0x8a4] = 5;
    window[0x8a8] = 2;
    CHECK(!browse.Apply(0x1f, 0x82, window, sizeof(window) - 1));
    CHECK(browse.Apply(0x1f, 0x82, window, sizeof(window)));
    const BtBrowseEntry* folder = browse.Entry(5);
    const BtBrowseEntry* track = browse.Entry(6);
    CHECK(folder && folder->folder && folder->on_current_path && folder->name == "Songs");
    CHECK(track && !track->folder && track->name == "Song" && !browse.Entry(7));

    window[0x228] = 7; // A mismatched second index invalidates the entire window.
    window[0x12] = 'X';
    CHECK(!browse.Apply(0x1f, 0x82, window, sizeof(window)));
    folder = browse.Entry(5);
    track = browse.Entry(6);
    CHECK(folder && track && folder->name == "Songs" && track->name == "Song");
    window[0x228] = 6;
    window[0x11] = 2; // The declared name overflows its record.
    CHECK(!browse.Apply(0x1f, 0x82, window, sizeof(window)));
    window[0x11] = 0;
    window[0x8a8] = 9;
    CHECK(!browse.Apply(0x1f, 0x82, window, sizeof(window)));

    browse.BeginNavigation();
    CHECK(!browse.Entry(5));
    window[0x8a8] = 2;
    CHECK(!browse.Apply(0x1f, 0x82, window, sizeof(window)));
    CHECK(browse.Apply(0x1f, 0x2e, count, sizeof(count)));
    CHECK(browse.Apply(0x1f, 0x82, window, sizeof(window)));

    uint8_t uid[] = {'t', 'r', 'a', 'c', 'k', '0', '0', '2'};
    CHECK(!browse.Apply(0x20, 0x52, uid, sizeof(uid) - 1));
    CHECK(browse.Apply(0x20, 0x52, uid, sizeof(uid)));
    CHECK(browse.IsPlayingTrack(6, "Song"));
    CHECK(!browse.IsPlayingTrack(6, "Other song"));
    CHECK(!browse.IsPlayingTrack(5, "Songs"));
}

void test_legacy_and_follow_notifications() {
    BtBrowse browse;
    const uint8_t count[] = {8, 0, 0, 0};
    CHECK(!browse.Apply(0x19, 0x2e, count, sizeof(count)));
    CHECK(browse.Apply(0x1f, 0x2e, count, sizeof(count)));
    uint8_t window[0x680] = {1};
    window[0xc] = 1;
    window[0x10] = 1;
    window[0x12] = 'A';
    window[0x67c] = 7;
    CHECK(browse.Apply(0x1f, 0x0f, window, sizeof(window)));
    CHECK(browse.Entry(7) && browse.Entry(7)->name == "A" && !browse.Entry(0));
    window[0] = 2;
    CHECK(!browse.Apply(0x1f, 0x0f, window, sizeof(window)));

    const uint8_t enabled[] = {1};
    const uint8_t start[] = {7, 0, 0, 0};
    uint8_t playing[0x108] = {6, 0, 0, 0, 1, 0, 1, 0, 'X'};
    CHECK(browse.Apply(0x20, 0x70, enabled, sizeof(enabled)) && browse.follow);
    CHECK(browse.Apply(0x20, 0x6f, start, sizeof(start)) && browse.follow_start == 7);
    CHECK(browse.Apply(0x20, 0x85, playing, sizeof(playing)) && browse.playing_index == 6);
    CHECK(!browse.Apply(0x20, 0x85, playing, sizeof(playing) - 1));
    uint8_t players[0x6dc] = {};
    CHECK(browse.Apply(0x1f, 0x0e, players, sizeof(players)));
    CHECK(!browse.Apply(0x1f, 0x0e, players, sizeof(players) - 1));
}

void test_commands() {
    BtBrowseEntry row = {};
    memcpy(row.uid, "01234567", 8);
    row.folder = true;
    row.charset = 106;
    row.name = "Albums";
    const uint8_t root[] = {0x22, 0x1e, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0};
    const uint8_t reset[] = {0x22, 0x82, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0};
    const uint8_t window[] = {0x22, 0x84, 0, 8, 2, 1, 0, 0, 6, 0, 0, 0};
    const uint8_t folder[] = {0x22, 0x1f, 0, 10, 1, '0', '1', '2', '3', '4', '5', '6', '7', 0};
    const uint8_t up[] = {0x22, 0x1f, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3};
    const uint8_t track[] = {0x22, 0x4b, 0, 8, '0', '1', '2', '3', '4', '5', '6', '7'};
    CHECK(matches(BtBrowseRootCommand(false), root));
    CHECK(matches(BtBrowseRootCommand(true), reset));
    CHECK(matches(BtBrowseWindowCommand(258, 6), window));
    CHECK(matches(BtBrowseItemCommand(row), folder));
    CHECK(matches(BtBrowseUpCommand(3), up));
    row.folder = false;
    CHECK(matches(BtBrowseItemCommand(row), track));
    const BtCommand pos = BtBrowsePositionCommand(258, &row);
    CHECK(pos.size() == 0x14a);
    if (pos.size() < 0x14a) return;
    CHECK(pos[0] == 0x22 && pos[1] == 0x85 && pos[2] == 1 && pos[3] == 0x46);
    CHECK(pos[4] == 2 && pos[5] == 1 && pos[8] == 1);
    CHECK(memcmp(&pos[12], "01234567", 8) == 0 && pos[20] == 1);
    CHECK(pos[22] == 106 && pos[24] == 6 && memcmp(&pos[26], "Albums", 6) == 0);
    CHECK(pos[0x11c] == 2 && pos[0x11d] == 1);
    const BtCommand pos_missing = BtBrowsePositionCommand(258, 0);
    CHECK(pos_missing.size() == 0x14a && pos_missing[8] == 0);
}

} // namespace

int main() {
    test_folder_and_window();
    test_legacy_and_follow_notifications();
    test_commands();
    return test_summary();
}
