#include "control_logic/subsystem/bt/bt_browse.h"

#include <algorithm>
#include <string.h>

namespace {

const unsigned kRecordSize = 0x114;
const unsigned kMaxNameSize = 0x100;

uint16_t ReadLe16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

uint32_t ReadLe32(const uint8_t* p) {
    return ReadLe16(p) | (static_cast<uint32_t>(ReadLe16(p + 2)) << 16);
}

void WriteLe(uint8_t* p, uint32_t value, unsigned size) {
    for (unsigned i = 0; i < size; ++i) p[i] = static_cast<uint8_t>(value >> (i * 8));
}

} // namespace

BtBrowse::BtBrowse() : total(0), depth(0), follow(false), follow_start(0), playing_index(UINT32_MAX) {}

void BtBrowse::BeginNavigation() {
    total = 0;
    playing_index = UINT32_MAX;
    m_entries.clear();
}

// 0x002c664c VBTAudioCache::UpdateCacheData
bool BtBrowse::StoreWindow(const uint8_t* data, bool legacy) {
    const uint32_t first = ReadLe32(data + (legacy ? 0x67c : 0x8a4));
    const uint32_t count = legacy ? data[0] : ReadLe32(data + 0x8a8);
    if (count != data[0] || count > (legacy ? 6u : 8u) || first > total || count > total - first) return false;
    BtBrowseEntry entries[8];
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t* record = data + 4 + i * kRecordSize;
        const uint16_t size = ReadLe16(record + 12);
        if (record[8] > 1 || size > kMaxNameSize || (!legacy && ReadLe32(record + 272) != first + i)) {
            return false;
        }
        BtBrowseEntry& entry = entries[i];
        memcpy(entry.uid, record, sizeof(entry.uid));
        entry.folder = record[8] == 0;
        entry.on_current_path = record[270] == 1;
        entry.charset = ReadLe16(record + 10);
        entry.name.assign(reinterpret_cast<const char*>(record + 14), size);
    }
    for (uint32_t i = 0; i < count; ++i) m_entries[first + i] = entries[i];
    return true;
}

// 0x000cb140 VBTProxy::RecieveVmfMsg (AVRCP browse notifications)
bool BtBrowse::Apply(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (group != 0x1f && group != 0x20) return false;
    if (!data) return false;
    switch (sub) {
    case 0x0e:
        // Stock browse page logs this reply. The addressed player is chosen by BT.
        return len == 0x6dc;
    case 0x0f:
        return len == 0x680 && StoreWindow(data, true);
    case 0x2e: {
        if (len != 4) return false;
        const uint32_t count = ReadLe32(data);
        if (count >= UINT16_MAX) return false;
        BeginNavigation();
        total = static_cast<uint16_t>(count);
        return true;
    }
    case 0x52:
        if (len != 8) return false;
        playing_uid.assign(data, data + len);
        playing_index = UINT32_MAX;
        return true;
    case 0x5b: {
        if (len != 0x104) return false;
        const uint16_t size = ReadLe16(data + 2);
        if (size > kMaxNameSize) return false;
        depth = data[0];
        path.assign(reinterpret_cast<const char*>(data + 4), size);
        return true;
    }
    case 0x6f:
        if (len != 4) return false;
        follow_start = ReadLe32(data);
        return true;
    case 0x70:
        if (len != 1) return false;
        follow = data[0] != 0;
        if (!follow) playing_index = UINT32_MAX;
        return true;
    case 0x82:
        return len == 0x8ac && StoreWindow(data, false);
    case 0x85:
        if (len != 0x108 || ReadLe16(data + 6) > kMaxNameSize) return false;
        playing_index = ReadLe32(data);
        return true;
    default:
        return false;
    }
}

const BtBrowseEntry* BtBrowse::Entry(uint32_t index) const {
    const std::map<uint32_t, BtBrowseEntry>::const_iterator it = m_entries.find(index);
    return it == m_entries.end() ? 0 : &it->second;
}

// 0x0010c260 BtBrowse::IsPlayingTrack
bool BtBrowse::IsPlayingTrack(uint32_t index, const std::string& title) const {
    const BtBrowseEntry* entry = Entry(index);
    if (!entry || entry->folder) return false;
    if (playing_uid.empty()) return index == playing_index;
    return playing_uid.size() == sizeof(entry->uid) && !title.empty() && title == entry->name &&
           memcmp(entry->uid, playing_uid.data(), sizeof(entry->uid)) == 0;
}

// 0x000c3a08 VBTProxy::OnBTAudioBrwReqRoot
// 0x000c3af0 VBTProxy::OnBTAudioBrwReqFloder
BtCommand BtBrowseRootCommand(bool reset_path) {
    uint8_t payload[12] = {};
    payload[8] = reset_path ? 5 : 3;
    return BtMakeCommand(reset_path ? 0x82 : 0x1e, payload, sizeof(payload));
}

// 0x000c3844 VBTProxy::OnBTAudioBrwReqListData
BtCommand BtBrowseWindowCommand(uint32_t first, uint32_t count) {
    uint8_t payload[8];
    WriteLe(payload, first, 4);
    WriteLe(payload + 4, count, 4);
    return BtMakeCommand(0x84, payload, sizeof(payload));
}

// 0x000c3d3c VBTProxy::OnBTAudioBrwReqTrackPlay
BtCommand BtBrowseItemCommand(const BtBrowseEntry& entry) {
    if (!entry.folder) return BtMakeCommand(0x4b, entry.uid, sizeof(entry.uid));
    uint8_t payload[10] = {1};
    memcpy(payload + 1, entry.uid, sizeof(entry.uid));
    return BtMakeCommand(0x1f, payload, sizeof(payload));
}

// 0x000c3b6c VBTProxy::OnBTAudioBrwReqFolderChg
BtCommand BtBrowseUpCommand(uint8_t levels) {
    uint8_t payload[10] = {};
    payload[9] = levels;
    return BtMakeCommand(0x1f, payload, sizeof(payload));
}

// 0x000c3924 VBTProxy::OnBTAudioBrwPositionChangCmd
BtCommand BtBrowsePositionCommand(uint32_t first, const BtBrowseEntry* entry) {
    uint8_t payload[0x146] = {};
    WriteLe(payload, first, 4);
    if (entry) {
        uint8_t* record = payload + 8;
        const size_t size = std::min<size_t>(entry->name.size(), kMaxNameSize);
        payload[4] = 1;
        memcpy(record, entry->uid, sizeof(entry->uid));
        record[8] = entry->folder ? 0 : 1;
        WriteLe(record + 10, entry->charset, 2);
        WriteLe(record + 12, static_cast<uint32_t>(size), 2);
        memcpy(record + 14, entry->name.data(), size);
        record[270] = entry->on_current_path ? 1 : 0;
        WriteLe(record + 272, first, 4);
    }
    return BtMakeCommand(0x85, payload, sizeof(payload));
}
