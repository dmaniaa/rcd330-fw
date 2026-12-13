#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BT_BT_BROWSE_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BT_BT_BROWSE_H

#include "control_logic/subsystem/bt/bt_state.h"

#include <map>

struct BtBrowseEntry {
    uint8_t uid[8];
    bool folder;
    bool on_current_path;
    uint16_t charset;
    std::string name;
};

struct BtBrowse {
    BtBrowse();
    void BeginNavigation();
    bool Apply(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len);
    const BtBrowseEntry* Entry(uint32_t index) const;
    bool IsPlayingTrack(uint32_t index, const std::string& title) const;

    uint16_t total;
    uint8_t depth;
    std::string path;
    bool follow;
    uint32_t follow_start;
    uint32_t playing_index;
    std::vector<uint8_t> playing_uid;

private:
    bool StoreWindow(const uint8_t* data, bool legacy);
    std::map<uint32_t, BtBrowseEntry> m_entries;
};

BtCommand BtBrowseRootCommand(bool reset_path);
BtCommand BtBrowseWindowCommand(uint32_t first, uint32_t count);
BtCommand BtBrowseItemCommand(const BtBrowseEntry& entry);
BtCommand BtBrowseUpCommand(uint8_t levels);
BtCommand BtBrowsePositionCommand(uint32_t first, const BtBrowseEntry* entry);

#endif
