// Validation and storage split from VBTProxy::RecieveVmfMsg (0x000cb140).
#include "control_logic/subsystem/bt/bt_state.h"

#include <algorithm>
#include <string.h>

namespace {

uint16_t ReadLe16(const uint8_t* data) {
    return data[0] | static_cast<uint16_t>(data[1]) << 8;
}

uint32_t ReadLe32(const uint8_t* data) {
    return ReadLe16(data) | static_cast<uint32_t>(ReadLe16(data + 2)) << 16;
}

std::string Text(const uint8_t* data, size_t length) {
    const char* text = reinterpret_cast<const char*>(data);
    const char* end = static_cast<const char*>(memchr(text, 0, length));
    return std::string(text, end ? end - text : length);
}

template <typename T>
bool Update(T& current, const T& next) {
    if (current == next) return false;
    current = next;
    return true;
}

bool ContainsDevice(const std::vector<BtDevice>& devices, uint8_t id) {
    for (size_t i = 0; i < devices.size(); ++i) {
        if (devices[i].id == id) return true;
    }
    return false;
}

std::vector<BtDevice> ReadPaired(const uint8_t* data) {
    std::vector<BtDevice> devices;
    for (int i = 0; i < 5; ++i, data += 0x13c) {
        if (!data[0] || ContainsDevice(devices, data[0])) continue;
        BtDevice device;
        device.id = data[0];
        memcpy(device.address, data + 4, sizeof(device.address));
        device.name = Text(data + 0xd, std::min<unsigned>(data[0xc], 128));
        device.services = ReadLe16(data + 0x8e);
        devices.push_back(device);
    }
    return devices;
}

bool ReadContacts(const uint8_t* data, std::vector<BtContact>* contacts) {
    const uint8_t count = data[1];
    if (count > 8) return false;
    data += 4;
    for (uint8_t i = 0; i < count; ++i, data += 400) {
        const uint8_t number_count = data[0xc5];
        if (number_count > 5) return false;
        BtContact contact;
        contact.index = ReadLe16(data);
        contact.name = Text(data + 2, 0xc3);
        for (uint8_t j = 0; j < number_count; ++j) {
            contact.numbers.push_back(Text(data + 0xd0 + j * 0x28, 32));
        }
        contacts->push_back(contact);
    }
    return true;
}

bool ReadCallHistory(const uint8_t* data, std::vector<BtContact>* recent) {
    const uint8_t count = data[0];
    if (count > 12) return false;
    data += 4;
    for (uint8_t i = 0; i < count; ++i, data += 0x108) {
        BtContact entry;
        entry.index = ReadLe16(data);
        entry.name = Text(data + 2, 65);
        entry.numbers.push_back(Text(data + 0xd0, 31));
        recent->push_back(entry);
    }
    return true;
}

// TM_BT_FAVORITES_NOTIFY_MSGID in the stock receiver at 0xcb140.
bool ReadFavorites(const uint8_t* data, bool last_name_first, std::vector<BtContact>* favorites) {
    for (uint8_t slot = 1; slot <= 4; ++slot, data += 0xac) {
        if (!data[0]) continue;
        if (data[0] != 1 || data[1] != slot) return false;
        BtContact entry;
        entry.index = slot;
        const std::string first = Text(data + 2, 64);
        const std::string last = Text(data + 0x43, 64);
        entry.name = last_name_first ? last : first;
        const std::string& second = last_name_first ? first : last;
        if (!entry.name.empty() && !second.empty()) entry.name += ' ';
        entry.name += second;
        entry.numbers.push_back(Text(data + 0x8c, 30));
        favorites->push_back(entry);
    }
    return true;
}

// TM_BT_OTHER_USER_PROFILES_NOTIFY_MSGID in the stock receiver at 0xcb140.
bool ReadOtherProfiles(const uint8_t* data, std::vector<BtUserProfile>* profiles) {
    const uint8_t count = data[0];
    if (count > 5) return false;
    data += 4;
    for (uint8_t i = 0; i < count; ++i, data += 0x90) {
        const BtUserProfile profile = {ReadLe32(data), Text(data + 4, 129)};
        if (!profile.id) return false;
        for (size_t j = 0; j < profiles->size(); ++j) {
            if ((*profiles)[j].id == profile.id) return false;
        }
        profiles->push_back(profile);
    }
    return true;
}

} // namespace

BtDevice::BtDevice() : id(0), services(0) {
    memset(address, 0, sizeof(address));
}

bool BtDevice::operator==(const BtDevice& other) const {
    return id == other.id && services == other.services && name == other.name &&
           memcmp(address, other.address, sizeof(address)) == 0;
}

bool BtContact::operator==(const BtContact& other) const {
    return index == other.index && name == other.name && numbers == other.numbers;
}

bool BtUserProfile::operator==(const BtUserProfile& other) const {
    return id == other.id && name == other.name;
}

BtCall::BtCall() : state(0), mode(0), seconds(0) {}

bool BtCall::operator==(const BtCall& other) const {
    return state == other.state && mode == other.mode && seconds == other.seconds &&
           name == other.name && number == other.number;
}

BtState::BtState()
    : powered(false), ready(false), searching(false), pairing(false), streaming(false),
      voice_dial(false), voice_available(false), private_audio(false), in_band_ring(false), discoverable(false),
      ringtone(0), sort_method(0), passkey(UINT32_MAX), pairing_result(UINT32_MAX), avrcp(0),
      player_flags(0), player_flags_valid(false), browse_connection(0), player_ready(false), repeat(0), shuffle(0),
      repeat_supported(0), shuffle_supported(0),
      battery(0xff), signal(0xff), call_count(0), contacts_received(false), recent_received(false),
      contacts_total(0), recent_total(0), elapsed_ms(UINT32_MAX), duration_ms(UINT32_MAX),
      m_hfp_disconnected(false) {}

const BtDevice* BtState::Connected(uint16_t profile) const {
    for (size_t i = 0; i < sizeof(connected) / sizeof(connected[0]); ++i) {
        if (connected[i].id && (connected[i].services & profile)) return &connected[i];
    }
    return 0;
}

const BtCall* BtState::IncomingCall() const {
    for (size_t i = 0; i < sizeof(calls) / sizeof(calls[0]); ++i) {
        if (calls[i].state == 5 || calls[i].state == 6) return &calls[i];
    }
    return 0;
}

const BtCall* BtState::CurrentCall() const {
    if (const BtCall* incoming = IncomingCall()) return incoming;
    for (size_t i = 0; i < sizeof(calls) / sizeof(calls[0]); ++i) {
        if (calls[i].state) return &calls[i];
    }
    return 0;
}

bool BtState::ClearCalls() {
    bool changed = Update(call_count, static_cast<uint8_t>(0));
    changed |= Update(private_audio, false);
    for (size_t i = 0; i < sizeof(calls) / sizeof(calls[0]); ++i) {
        changed |= Update(calls[i], BtCall());
    }
    return changed;
}

bool BtState::ClearAudio() {
    bool changed = Update(streaming, false);
    changed |= Update(avrcp, static_cast<uint8_t>(0));
    changed |= Update(player_flags, static_cast<uint8_t>(0));
    changed |= Update(player_flags_valid, false);
    changed |= Update(browse_connection, static_cast<uint8_t>(0));
    changed |= Update(player_ready, false);
    changed |= Update(repeat, static_cast<uint8_t>(0));
    changed |= Update(shuffle, static_cast<uint8_t>(0));
    changed |= Update(repeat_supported, static_cast<uint8_t>(0));
    changed |= Update(shuffle_supported, static_cast<uint8_t>(0));
    changed |= Update(elapsed_ms, UINT32_MAX);
    changed |= Update(duration_ms, UINT32_MAX);
    changed |= Update(playing_uid, std::vector<uint8_t>());
    changed |= Update(title, std::string());
    changed |= Update(artist, std::string());
    changed |= Update(album, std::string());
    return changed;
}

bool BtState::UpdateConnection(bool up, const uint8_t* data) {
    const uint8_t id = data[up ? 8 : 10];
    const uint32_t result = ReadLe32(data);
    if (!id || (result != 0 && (!up || result != 0x80))) return false;
    int slot = -1;
    for (int i = 0; i < 2; ++i) {
        if (connected[i].id == id) {
            slot = i;
            break;
        }
        if (slot < 0 && !connected[i].id) slot = i;
    }
    if (slot < 0 || (!up && connected[slot].id != id)) return false;

    const BtDevice* old_hfp = Connected(kBtProfileHfp);
    const uint8_t old_hfp_id = old_hfp ? old_hfp->id : 0;
    const bool lost_hfp = connected[slot].services & kBtProfileHfp;
    const bool lost_audio = connected[slot].services & kBtProfileA2dp;
    const uint16_t services = ReadLe16(data + (up ? 6 : 8));
    BtDevice device = up || services ? connected[slot] : BtDevice();
    if (up) {
        device.id = id;
        device.name = Text(data + 10, std::min<unsigned>(data[9], 128));
        for (size_t i = 0; i < paired.size(); ++i) {
            if (paired[i].id == id) memcpy(device.address, paired[i].address, sizeof(device.address));
        }
    }
    if (services) device.services = services;

    bool changed = Update(connected[slot], device);
    const BtDevice* new_hfp = Connected(kBtProfileHfp);
    if (old_hfp_id && (!new_hfp || new_hfp->id != old_hfp_id)) {
        changed |= Update(favorites, std::vector<BtContact>());
        changed |= Update(other_profiles, std::vector<BtUserProfile>());
    }
    if (new_hfp) {
        m_hfp_disconnected = false;
    } else if (lost_hfp) {
        m_hfp_disconnected = true;
        changed |= ClearCalls();
        changed |= Update(contacts, std::vector<BtContact>());
        changed |= Update(recent, std::vector<BtContact>());
        changed |= Update(contacts_received, false);
        changed |= Update(recent_received, false);
        changed |= Update(contacts_total, static_cast<uint16_t>(0));
        changed |= Update(recent_total, static_cast<uint16_t>(0));
        changed |= Update(signal, static_cast<uint8_t>(0xff));
        changed |= Update(battery, static_cast<uint8_t>(0xff));
        changed |= Update(voice_dial, false);
        changed |= Update(voice_available, false);
    }
    if (lost_audio && !Connected(kBtProfileA2dp)) changed |= ClearAudio();
    return changed;
}

bool BtState::UpdateCall(const uint8_t* data) {
    const uint8_t id = data[0x24];
    const uint8_t count = data[0x25];
    if (!count) return ClearCalls();
    if (m_hfp_disconnected || id < 1 || id > 6 || count > 6) return false;
    BtCall call;
    call.state = data[1];
    call.mode = data[2];
    call.number = Text(data + 5, std::min<unsigned>(data[4], 31));
    call.name = Text(data + 0x31, std::min<unsigned>(data[0x30], 65));
    if (call.name.empty()) {
        call.name = Text(data + 0xb5, std::min<unsigned>(data[0xb4], 65));
        const std::string last = Text(data + 0x73, std::min<unsigned>(data[0x72], 65));
        if (!last.empty()) call.name += (call.name.empty() ? "" : " ") + last;
    }
    if (calls[id - 1].number == call.number) call.seconds = calls[id - 1].seconds;

    const bool count_changed = count != call_count;
    bool changed = Update(call_count, count);
    changed |= Update(calls[id - 1], call);
    if (count_changed) {
        for (unsigned i = 0; i < 6; ++i) {
            if (i + 1 != id) changed |= Update(calls[i], BtCall());
        }
    }
    return changed;
}

bool BtState::Apply(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len) {
    if ((group == 0x1f || group == 0x20) && sub == 0x72) return len == 0 && Update(player_ready, true);
    if (!data || len == 0) return false;
    if (group == 0x26 || group == 0x27) {
        if (sub != 3 && sub != 7 && sub != 8) return false;
        if (sub == 3 && data[0] > 1) return false;
        bool changed = Update(searching, sub == 8 || (sub == 3 && data[0] == 1));
        changed |= Update(pairing, sub == 3 && data[0] == 0);
        return changed;
    }
    if (group != 0x1f && group != 0x20) return false;

    switch (sub) {
    case 2: {
        if (len < 0x90 || data[2] >= 30) return false;
        BtDevice device;
        device.id = data[2];
        device.services = ReadLe16(data);
        memcpy(device.address, data + 4, sizeof(device.address));
        device.name = Text(data + 0x10, std::min<unsigned>(data[0xf], 128));
        if (device.name.empty()) return false;
        for (size_t i = 0; i < discovered.size(); ++i) {
            if (discovered[i].id == device.id) return Update(discovered[i], device);
        }
        discovered.push_back(device);
        return true;
    }
    case 3:
        return Update(searching, false);
    case 5: {
        if (len < 0x90 || ReadLe32(data) > 999999) return false;
        BtDevice remote = remote_device;
        memcpy(remote.address, data + 4, sizeof(remote.address));
        remote.name = Text(data + 0x0d, std::min<unsigned>(data[0x0c], 128));
        bool changed = Update(pairing, true);
        changed |= Update(passkey, ReadLe32(data));
        changed |= Update(remote_device, remote);
        return changed;
    }
    case 6: {
        if (len < 0x62c) return false;
        const bool changed = Update(paired, ReadPaired(data));
        if (changed) {
            for (size_t i = 0; i < paired.size(); ++i) {
                for (int j = 0; j < 2; ++j) {
                    if (paired[i].id == connected[j].id) {
                        memcpy(connected[j].address, paired[i].address, sizeof(connected[j].address));
                    }
                }
            }
        }
        return changed;
    }
    case 7:
    case 8:
        return len >= 0x8c && UpdateConnection(sub == 7, data);
    case 9:
        return len >= 0xf8 && UpdateCall(data);
    case 0x0a:
        return len >= 3 && call_count && data[0] >= 1 && data[0] <= 6 &&
               calls[data[0] - 1].state &&
               Update(calls[data[0] - 1].seconds, ReadLe16(data + 1));
    case 0x0b: {
        if (len < 0xf3) return false;
        bool changed = Update(title, Text(data + 1, std::min<unsigned>(data[0], 80)));
        changed |= Update(artist, Text(data + 0x52, std::min<unsigned>(data[0x51], 80)));
        changed |= Update(album, Text(data + 0xa3, std::min<unsigned>(data[0xa2], 80)));
        return changed;
    }
    case 0x0d: {
        const bool changed = Update(player_flags_valid, true);
        return Update(player_flags, data[0]) || changed;
    }
    case 0x15: {
        bool changed = Update(powered, false);
        changed |= Update(searching, false);
        changed |= Update(pairing, false);
        changed |= Update(passkey, UINT32_MAX);
        changed |= Update(pairing_result, UINT32_MAX);
        changed |= Update(discovered, std::vector<BtDevice>());
        changed |= Update(connected[0], BtDevice());
        changed |= Update(connected[1], BtDevice());
        changed |= Update(favorites, std::vector<BtContact>());
        changed |= Update(other_profiles, std::vector<BtUserProfile>());
        changed |= Update(contacts, std::vector<BtContact>());
        changed |= Update(recent, std::vector<BtContact>());
        changed |= Update(contacts_received, false);
        changed |= Update(recent_received, false);
        changed |= Update(contacts_total, static_cast<uint16_t>(0));
        changed |= Update(recent_total, static_cast<uint16_t>(0));
        changed |= Update(signal, static_cast<uint8_t>(0xff));
        changed |= Update(battery, static_cast<uint8_t>(0xff));
        changed |= Update(voice_dial, false);
        m_hfp_disconnected = true;
        changed |= ClearCalls();
        changed |= ClearAudio();
        return changed;
    }
    case 0x16:
        return Update(powered, true);
    case 0x1a:
        return data[0] >= 1 && data[0] <= 4 && Update(repeat, static_cast<uint8_t>(data[0] - 1));
    case 0x1b:
        return data[0] >= 1 && data[0] <= 3 && Update(shuffle, static_cast<uint8_t>(data[0] - 1));
    case 0x1c:
        return Update(in_band_ring, data[0] == 1);
    case 0x1e:
        return len >= 4 && Update(elapsed_ms, ReadLe32(data));
    case 0x20: {
        std::vector<BtContact> list;
        if (len < 0xc84 || !ReadContacts(data, &list)) return false;
        const bool changed = Update(contacts_received, true);
        return Update(contacts, list) || changed;
    }
    case 0x21: {
        std::vector<BtContact> list;
        if (len < 0xc64 || !ReadCallHistory(data, &list)) return false;
        const bool changed = Update(recent_received, true);
        return Update(recent, list) || changed;
    }
    case 0x25:
        return Update(signal, data[0]);
    case 0x27:
        return Update(battery, data[0]);
    case 0x2a:
        return Update(voice_available, data[0] != 0);
    case 0x28:
        return len >= 4 && Update(duration_ms, ReadLe32(data));
    case 0x38:
        return Update(sort_method, data[0]);
    case 0x39:
        return Update(ringtone, data[0]);
    case 0x3a: {
        std::vector<BtContact> list;
        return !m_hfp_disconnected && len >= 0x2b0 && ReadFavorites(data, sort_method == 1, &list) &&
               Update(favorites, list);
    }
    case 0x3b: {
        std::vector<BtUserProfile> list;
        return !m_hfp_disconnected && len >= 0x2d4 && ReadOtherProfiles(data, &list) &&
               Update(other_profiles, list);
    }
    case 0x3c: {
        if (len < 0x90) return false;
        bool changed = Update(pairing_result, ReadLe32(data));
        changed |= Update(passkey, UINT32_MAX);
        changed |= Update(pairing, false);
        return changed;
    }
    case 0x3e:
        return len >= 2 && ReadLe16(data) <= 1 && Update(ready, ReadLe16(data) == 0);
    case 0x41:
        return Update(discoverable, (data[0] & 1) != 0);
    case 0x43:
        return len >= 2 && data[0] == 0 && data[1] <= len - 2 &&
               Update(friendly_name, Text(data + 2, std::min<unsigned>(data[1], 128)));
    case 0x44:
        return Update(voice_dial, data[0] != 0);
    case 0x47:
        return Update(private_audio, data[0] != 0);
    case 0x4b: {
        if (len < 0x10) return false;
        BtDevice device;
        const uint32_t result = ReadLe32(data);
        if (result == 0) {
            device.services = ReadLe16(data + 4);
            memcpy(device.address, data + 8, sizeof(device.address));
        }
        bool changed = Update(remote_device, device);
        changed |= Update(pairing_result, result);
        return changed;
    }
    case 0x4c:
        return Update(repeat_supported, static_cast<uint8_t>(data[0] == 0xff ? 0 : data[0] & 0x0f));
    case 0x4d:
        return Update(shuffle_supported, static_cast<uint8_t>(data[0] == 0xff ? 0 : data[0] & 7));
    case 0x52:
        if (len < 8 || !Update(playing_uid, std::vector<uint8_t>(data, data + 8))) return false;
        title.clear();
        artist.clear();
        album.clear();
        elapsed_ms = duration_ms = UINT32_MAX;
        return true;
    case 0x53:
        return Update(avrcp, data[0]);
    case 0x55:
        return len >= 4 && data[0] == 1 &&
               Update(recent_total, static_cast<uint16_t>(data[1] + data[2] + data[3]));
    case 0x56:
        return len >= 6 && data[0] == 0 && Update(contacts_total, ReadLe16(data + 4));
    case 0x5c:
        return Update(browse_connection, data[0]);
    case 0x74:
        return data[0] <= 1 && Update(streaming, data[0] == 1);
    default:
        return false;
    }
}

BtCommand BtMakeCommand(uint8_t sub, const uint8_t* payload, uint16_t length, uint8_t group) {
    if (!payload && length) return BtCommand();
    BtCommand cmd(4, 0);
    cmd[0] = group;
    cmd[1] = sub;
    cmd[2] = static_cast<uint8_t>(length >> 8);
    cmd[3] = static_cast<uint8_t>(length);
    if (length) cmd.insert(cmd.end(), payload, payload + length);
    return cmd;
}

// 0x001c3794 BtDefaultRadioName
std::string BtDefaultRadioName(int lang, uint8_t platform_sub) {
    if (platform_sub == 1) return "Skoda Radio";
    // STOCK-QUIRK: the final letter of Устp is Latin p.
    if (lang == 3) return "Устp. VW";
    if (lang == 2) return "Rádio VW";
    return "VW Radio";
}

// 0x00167884 BtLanguageNameCommand
// DEVIATION: retain custom or unknown names without rewriting them. Zero-fill
// the 128-byte radio name instead of copying beyond the stock 60-byte buffer.
BtCommand BtLanguageNameCommand(const std::string& current, int lang) {
    if (lang < 0 || lang > 4 || (current != "VW Radio" && current != BtDefaultRadioName(2, 0) &&
                                 current != BtDefaultRadioName(3, 0))) return BtCommand();
    const std::string name = BtDefaultRadioName(lang, 0);
    uint8_t payload[129] = {128};
    memcpy(payload + 1, name.data(), name.size());
    return BtMakeCommand(0x3e, payload, sizeof(payload));
}

BtCommand BtPowerCommand(bool on) {
    const uint8_t payload = 0;
    return BtMakeCommand(on ? 1 : 2, &payload, 1);
}

// Body split from stock OnBTSetNumberDialCmd (0x000c105c) and SetBTDialNum (0x000c295c).
BtCommand BtDialCommand(const std::string& number) {
    if (number.empty() || number.size() > kBtDialCapacity ||
        number.find_first_not_of("0123456789+*#") != std::string::npos) return BtCommand();
    uint8_t payload[kBtDialCapacity + 1];
    payload[0] = static_cast<uint8_t>(number.size());
    memcpy(payload + 1, number.data(), number.size());
    return BtMakeCommand(0x0a, payload, payload[0] + 1);
}

// 0x000c1714 VBTProxy::OnBTReqHoldAndAcceptCmd
BtCommand BtIncomingCallCommand(uint8_t state, bool answer) {
    if (state == 5) return BtMakeCommand(answer ? 0x0d : 0x0e);
    if (state == 6) return BtMakeCommand(answer ? 0x2a : 0x2b);
    return BtCommand();
}

// Body split from stock OnBTConnectCmd (0x000bfb44).
BtCommand BtConnectCommand(const BtDevice& device, uint16_t profile) {
    uint8_t payload[12] = {
        static_cast<uint8_t>(profile >> 8), static_cast<uint8_t>(profile),
        static_cast<uint8_t>(device.services >> 8), static_cast<uint8_t>(device.services)
    };
    memcpy(payload + 4, device.address, sizeof(device.address));
    return BtMakeCommand(8, payload, sizeof(payload));
}

BtCommand BtContactsCommand(uint16_t first, uint16_t last, uint8_t direction) {
    const uint8_t payload[] = {
        static_cast<uint8_t>(first >> 8), static_cast<uint8_t>(first),
        static_cast<uint8_t>(last >> 8), static_cast<uint8_t>(last), direction
    };
    return BtMakeCommand(0x28, payload, sizeof(payload));
}

BtCommand BtHistoryCommand(uint8_t type, uint8_t first, uint8_t last) {
    const uint8_t payload[] = {type, first, last};
    return BtMakeCommand(0x27, payload, sizeof(payload));
}

// The daemon derives the number type when it stores the favorite.
// 0x000c1d60 VBTProxy::OnBTAddFavCmd
BtCommand BtAddFavoriteCommand(uint8_t slot, const std::string& name, const std::string& number) {
    if (slot < 1 || slot > 4 || name.size() > 64 || number.empty() || number.size() > 30 ||
        name.find('\0') != std::string::npos || number.find('\0') != std::string::npos) return BtCommand();
    uint8_t payload[5 + 64 + 30];
    payload[0] = slot;
    payload[1] = static_cast<uint8_t>(name.size());
    memcpy(payload + 2, name.data(), name.size());
    payload[2 + name.size()] = 0;  // Empty last name.
    payload[3 + name.size()] = 0;  // Unspecified phone type.
    payload[4 + name.size()] = static_cast<uint8_t>(number.size());
    memcpy(payload + 5 + name.size(), number.data(), number.size());
    return BtMakeCommand(0x43, payload, 5 + name.size() + number.size());
}

// 0x000c1ea8 VBTProxy::OnBTDelOneProfileCmd
BtCommand BtDeleteProfileCommand(uint32_t id) {
    if (!id) return BtCommand();
    const uint8_t payload[] = {
        static_cast<uint8_t>(id), static_cast<uint8_t>(id >> 8),
        static_cast<uint8_t>(id >> 16), static_cast<uint8_t>(id >> 24)
    };
    return BtMakeCommand(0x3a, payload, sizeof(payload));
}

BtCommand BtPlayerModeCommand(uint8_t kind, uint8_t mode) {
    const uint8_t payload[] = {kind, mode};
    return BtMakeCommand(0x22, payload, sizeof(payload));
}

// The wire is one-based. HMI mode indices are zero-based (0xc6200 / 0xc6418).
BtCommand BtCyclePlayerMode(uint8_t kind, uint8_t current, uint8_t supported) {
    const unsigned count = kind == 2 ? 4 : 3;
    for (unsigned step = 1; step <= count; ++step) {
        const unsigned mode = (current + step) % count;
        if (supported & (1u << mode)) return BtPlayerModeCommand(kind, mode + 1);
    }
    return BtCommand();
}

// HFP actions from the 0x5e and 0x9e branches of VIPKeyControl (0x576b0).
BtCommand BtSteeringCallCommand(uint8_t key, uint8_t call_state, bool private_audio) {
    if (key == 0x5e) {
        if (call_state == 5) return BtMakeCommand(0x0d);
        if (call_state >= 1 && call_state <= 4) return BtMakeCommand(0x0c);
    } else if (key == 0x9e) {
        if (call_state == 5) return BtMakeCommand(0x0e);
        if (call_state == 1 || call_state == 2) {
            const uint8_t to_phone = private_audio ? 0 : 1;
            return BtMakeCommand(0x11, &to_phone, 1);
        }
    }
    return BtCommand();
}

uint8_t BtAlertPopupForVmf(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len,
                           bool wait_59_shown, bool conn_57_shown, bool conn_user_abort,
                           std::string* device_name) {
    if (device_name) device_name->clear();
    if ((group != 0x1f && group != 0x20) || !data) return 0;
    switch (sub) {
    case 0x08: {
        if (len < 0x8c) return 0;
        const uint32_t res = ReadLe32(data);
        const uint16_t prof = ReadLe16(data + 6);
        if (res != 0 && (prof & (kBtProfileHfp | kBtProfileA2dp)) != 0) {
            if (device_name) {
                const unsigned nlen = std::min<unsigned>(data[0x0b], 0x80u);
                *device_name = Text(data + 0x0c, nlen);
            }
            return 0x40;
        }
        return 0;
    }
    case 0x13:
        if (len >= 1 && wait_59_shown && (data[0] == 1 || data[0] == 3)) return 0x3d;
        return 0;
    case 0x14:
        if (len >= 1 && wait_59_shown && (data[0] == 1 || data[0] == 3)) return 0x5c;
        return 0;
    case 0x2b:
        if (len < 2) return 0;
        if (device_name && data[1] > 0) {
            const unsigned avail = len > 2 ? static_cast<unsigned>(len - 2) : 0u;
            const unsigned nlen = std::min<unsigned>(std::min<unsigned>(data[1], 0x80u), avail);
            *device_name = Text(data + 2, nlen);
        }
        return 0x32;
    case 0x2d:
        if (len >= 1 && data[0] != 1 && conn_57_shown && conn_user_abort) return 0x3b;
        return 0;
    case 0x3c: {
        if (len < 0x90) return 0;
        const uint32_t st = ReadLe32(data);
        if (st == 4 || st == 0x0e) {
            if (device_name) {
                const unsigned nlen = std::min<unsigned>(data[0x0d], 0x80u);
                *device_name = Text(data + 0x0e, nlen);
            }
            return st == 0x0e ? 0x35 : 0x33;
        }
        return 0;
    }
    case 0x3d: {
        if (len < 0x94) return 0;
        const uint32_t st = ReadLe32(data);
        const uint8_t mode = data[4];
        if (mode == 0 && st != 0 && st != 0x0b) {
            if (device_name) {
                const unsigned nlen = std::min<unsigned>(data[0x10], 0x80u);
                *device_name = Text(data + 0x11, nlen);
            }
            return 0x36;
        }
        return 0;
    }
    case 0x3e:
        if (len >= 2 && wait_59_shown && data[0] == 1 && data[1] == 0) return 0x8c;
        return 0;
    case 0x4b: {
        if (len < 6) return 0;
        const uint32_t st = ReadLe32(data);
        const uint16_t service = ReadLe16(data + 4);
        if (st == 4 || (st == 0 && (service & 6) == 0)) return 0x36;
        return 0;
    }
    default:
        return 0;
    }
}
