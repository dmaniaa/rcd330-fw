#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BT_BT_STATE_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_BT_BT_STATE_H

#include <stdint.h>

#include <string>
#include <vector>

enum {
    kBtProfileHfp = 0x02,
    kBtProfileAvrcp = 0x04,
    kBtProfileA2dp = 0x08,
    kBtDialCapacity = 40
};

struct BtDevice {
    BtDevice();
    bool operator==(const BtDevice& other) const;

    uint8_t id;
    uint8_t address[8];
    uint16_t services;
    std::string name;
};

struct BtContact {
    bool operator==(const BtContact& other) const;

    uint16_t index;
    std::string name;
    std::vector<std::string> numbers;
};

struct BtUserProfile {
    bool operator==(const BtUserProfile& other) const;

    uint32_t id;
    std::string name;
};

struct BtCall {
    BtCall();
    bool operator==(const BtCall& other) const;

    uint8_t state;
    uint8_t mode;
    uint16_t seconds;
    std::string name;
    std::string number;
};

struct BtState {
    BtState();

    // Returns true when the payload changes cached state.
    bool Apply(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len);
    const BtDevice* Connected(uint16_t profile) const;
    const BtCall* IncomingCall() const;
    const BtCall* CurrentCall() const;

    bool powered;
    bool ready;
    bool searching;
    bool pairing;
    bool streaming;
    bool voice_dial;
    bool voice_available;
    bool private_audio;
    bool in_band_ring;
    bool discoverable;
    uint8_t ringtone;
    uint8_t sort_method;
    uint32_t passkey;
    uint32_t pairing_result;
    uint8_t avrcp;
    uint8_t player_flags;
    bool player_flags_valid;
    bool IsPlaying() const { return player_flags_valid ? (player_flags & 1) != 0 : streaming; }
    uint8_t browse_connection;
    bool player_ready;
    uint8_t repeat;
    uint8_t shuffle;
    uint8_t repeat_supported;
    uint8_t shuffle_supported;
    uint8_t battery;
    uint8_t signal;
    uint8_t call_count;
    bool contacts_received;
    bool recent_received;
    uint16_t contacts_total;
    uint16_t recent_total;
    uint32_t elapsed_ms;
    uint32_t duration_ms;
    std::string friendly_name;
    std::string title;
    std::string album;
    std::string artist;
    std::vector<uint8_t> playing_uid;
    std::vector<BtDevice> paired;
    std::vector<BtDevice> discovered;
    std::vector<BtContact> contacts;
    std::vector<BtContact> recent;
    std::vector<BtContact> favorites;
    std::vector<BtUserProfile> other_profiles;
    BtDevice remote_device;
    BtDevice connected[2];
    BtCall calls[6];

private:
    bool UpdateConnection(bool up, const uint8_t* data);
    bool UpdateCall(const uint8_t* data);
    bool ClearCalls();
    bool ClearAudio();
    bool m_hfp_disconnected;
};

typedef std::vector<uint8_t> BtCommand;
BtCommand BtMakeCommand(uint8_t sub, const uint8_t* payload = 0, uint16_t length = 0,
                        uint8_t group = 0x22);
std::string BtDefaultRadioName(int lang, uint8_t platform_sub);
BtCommand BtLanguageNameCommand(const std::string& current, int lang);
BtCommand BtPowerCommand(bool on);
BtCommand BtDialCommand(const std::string& number);
BtCommand BtIncomingCallCommand(uint8_t state, bool answer);
BtCommand BtConnectCommand(const BtDevice& device, uint16_t profile);
BtCommand BtContactsCommand(uint16_t first, uint16_t last, uint8_t direction);
BtCommand BtHistoryCommand(uint8_t type, uint8_t first, uint8_t last);
BtCommand BtAddFavoriteCommand(uint8_t slot, const std::string& name, const std::string& number);
BtCommand BtDeleteProfileCommand(uint32_t id);
BtCommand BtPlayerModeCommand(uint8_t kind, uint8_t mode);
BtCommand BtCyclePlayerMode(uint8_t kind, uint8_t current, uint8_t supported);

BtCommand BtSteeringCallCommand(uint8_t key, uint8_t call_state, bool private_audio);

// Stock 0x000cb140: map a BT VMF error/abort notification (group 0x1f/0x20) to its
// stock popup slot ID (0 when no alert popup should be shown) and optional device name.
uint8_t BtAlertPopupForVmf(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len,
                           bool wait_59_shown, bool conn_57_shown, bool conn_user_abort,
                           std::string* device_name = 0);

#endif
