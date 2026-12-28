// Stock source: control_logic/subsystem/bt/vbtproxy.cpp
#include "control_logic/subsystem/bt/vbtproxy.h"

#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/vdisplaytask.h"
#include "service/osal/osal_api.h"

namespace {

const char kFile[] = "control_logic/subsystem/bt/vbtproxy.cpp";
const uint8_t kGroups[4] = {0x20, 0x1f, 0x27, 0x26};
VBTProxy* g_btProxy = 0;

bool IsBrowseNotification(uint8_t group, uint8_t sub) {
    if (group != 0x1f && group != 0x20) return false;
    switch (sub) {
    case 0x0e: case 0x0f: case 0x2e: case 0x5a: case 0x5b: case 0x5c:
    case 0x6f: case 0x70: case 0x82: case 0x85:
        return true;
    default:
        return false;
    }
}

bool IsConnectReply(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len) {
    if ((group != 0x1f && group != 0x20) || !data) return false;
    if (sub == 7) return len == 0x8c;
    return sub == 0x3e && len >= 2 && data[0] <= 1 && data[1] == 0;
}

} // namespace

VBTProxy::VBTProxy() : m_coding(0), m_source_page(0), m_rejecting_call(false), m_accepting_call(false) {}

// 0x000bf734 VBTProxy::Instance
VBTProxy* VBTProxy::Instance() {
    if (!g_btProxy) g_btProxy = new VBTProxy();
    return g_btProxy;
}

// 0x000bf780 VBTProxy::Init
void VBTProxy::Init() {
    RegisterVmfGroup(kGroups, sizeof(kGroups));
}

// 0x000c8954 VBTProxy::SetBtCoding
void VBTProxy::SetBtCoding(uint8_t coding) {
    QMutexLocker lock(&m_mutex);
    m_coding = coding;
}

// 0x000c2b90 VBTProxy::GetA2dpConnectState
uint8_t VBTProxy::GetA2dpConnectState() const {
    QMutexLocker lock(&m_mutex);
    return m_state.Connected(kBtProfileA2dp) != 0;
}

// 0x000c32e0 VBTProxy::GetCallNum
uint8_t VBTProxy::GetCallNum() const {
    QMutexLocker lock(&m_mutex);
    return m_state.call_count;
}

// 0x000c89a8 VBTProxy::IsBtFunctionAvailable
bool VBTProxy::IsBtFunctionAvailable() const {
    VPowerProxy* power = VPowerProxy::Instance();
    if ((power->GetBtCodingFlags() & 1) == 0) return false;
    if (power->GetPlatformType() != 2) return true;
    QMutexLocker lock(&m_mutex);
    return (m_coding & 1) != 0 && VPSSProxy::Instance()->IsBtConfiguredForMqb();
}

// 0x000c89f8 VBTProxy::IsPhoneFunctionAvailable
bool VBTProxy::IsPhoneFunctionAvailable() const {
    VPowerProxy* power = VPowerProxy::Instance();
    if ((power->GetBtCodingFlags() & 1) == 0) return false;
    if (power->GetPlatformType() != 2) return true;
    QMutexLocker lock(&m_mutex);
    return (m_coding & 5) == 5;
}

// 0x000c5d2c VBTProxy::IsBtSearching
uint8_t VBTProxy::IsBtSearching() const {
    QMutexLocker lock(&m_mutex);
    return m_state.searching;
}

// 0x000c5d0c VBTProxy::IsBtPairing
uint8_t VBTProxy::IsBtPairing() const {
    QMutexLocker lock(&m_mutex);
    return m_state.pairing;
}

const BtDevice* VBTProxy::AudioDeviceAt(int index) const {
    for (size_t i = 0; i < m_state.paired.size(); ++i) {
        const BtDevice& device = m_state.paired[i];
        if ((device.services & (kBtProfileA2dp | kBtProfileAvrcp)) && index-- == 0) return &device;
    }
    return 0;
}

// 0x000c4cd8 VBTProxy::GetPairedBtAudioListNum
int VBTProxy::GetPairedBtAudioListNum() const {
    QMutexLocker lock(&m_mutex);
    int audio_devices = 0;
    for (size_t i = 0; i < m_state.paired.size(); ++i) {
        if (m_state.paired[i].services & (kBtProfileA2dp | kBtProfileAvrcp)) ++audio_devices;
    }
    const int paired = static_cast<int>(m_state.paired.size());
    log_simple("INFO", " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    printlog(3, "INFO", kFile, "getPairedBtAudioListNum", 0x27d6,
             " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    return audio_devices;
}

// 0x000c4dcc VBTProxy::GetPairedBtAudioListName
QString VBTProxy::GetPairedBtAudioListName(int index) const {
    QMutexLocker lock(&m_mutex);
    const BtDevice* device = AudioDeviceAt(index);
    return device ? QString::fromUtf8(device->name.c_str()) : QString();
}

// 0x000c4f30 VBTProxy::GetPairedBtAudioListDevid
uint8_t VBTProxy::GetPairedBtAudioListDevid(int index) const {
    QMutexLocker lock(&m_mutex);
    const BtDevice* device = AudioDeviceAt(index);
    return device ? device->id : 0;
}

// 0x000c5830 VBTProxy::GetConnectedA2dpDevid
uint16_t VBTProxy::GetConnectedA2dpDevid() const {
    QMutexLocker lock(&m_mutex);
    const BtDevice* device = m_state.Connected(kBtProfileA2dp);
    return device ? device->id : 0;
}

// 0x000c5980 VBTProxy::IsA2dpConnected
uint8_t VBTProxy::IsA2dpConnected() const {
    return GetA2dpConnectState();
}

// 0x000c579c VBTProxy::IsBtReady
uint8_t VBTProxy::IsBtReady() const {
    QMutexLocker lock(&m_mutex);
    return m_state.ready;
}

// 0x000c67a8 VBTProxy::GetBtSourcePage
uint8_t VBTProxy::GetBtSourcePage() const {
    QMutexLocker lock(&m_mutex);
    return m_source_page;
}

// 0x000c67b8 VBTProxy::SetBtSourcePage
void VBTProxy::SetBtSourcePage(uint8_t screen) {
    QMutexLocker lock(&m_mutex);
    m_source_page = screen;
}

BtState VBTProxy::GetState() const {
    QMutexLocker lock(&m_mutex);
    return m_state;
}

bool VBTProxy::SendCommand(const BtCommand& command) {
    if (command.empty() || !SendVmfMsg(&command[0], static_cast<uint32_t>(command.size()))) return false;
    log_simple("INFO", " ==== HMI ==== INFO: BT TX %02x:%02x length=%u",
               command[0], command[1], static_cast<unsigned>(command.size() - 4));
    return true;
}

void VBTProxy::RequestPairedDevices() {
    // OnBTReqPairedNumberCmd (0x000c123c), OnBTReqPairedListCmd (0x000c1488).
    SendCommand(BtMakeCommand(0x24));
    SendCommand(BtMakeCommand(0x26));
}

// 0x000c0d48 VBTProxy::OnBTSetSearchCmd
bool VBTProxy::StartSearch() {
    {
        QMutexLocker lock(&m_mutex);
        if (m_state.searching) return false;
        m_state.discovered.clear();
        m_state.pairing_result = UINT32_MAX;
        m_state.searching = true;
    }
    if (SendCommand(BtMakeCommand(3))) return true;
    QMutexLocker lock(&m_mutex);
    m_state.searching = false;
    return false;
}

// 0x000c8858 VBTProxy::setBtAudioPlaying
void VBTProxy::ResetAudioCmdComplete() {
    QMutexLocker lock(&m_mutex);
    m_state.player_ready = false;
}

bool VBTProxy::ConfirmPair(bool accept) {
    if (!SendCommand(BtMakeCommand(accept ? 0x1a : 0x1b))) return false;
    QMutexLocker lock(&m_mutex);
    m_state.passkey = UINT32_MAX;
    return true;
}

// 0x000bfb44 VBTProxy::OnBTConnectCmd
bool VBTProxy::RequestConnect(uint8_t device_id, uint16_t profile) {
    const BtState state = GetState();
    const uint16_t support = profile == kBtProfileAvrcp ? kBtProfileAvrcp | kBtProfileA2dp : profile;
    for (size_t i = 0; device_id && i < state.paired.size(); ++i) {
        if (state.paired[i].id == device_id && (state.paired[i].services & support)) {
            return SendCommand(BtConnectCommand(state.paired[i], profile));
        }
    }
    return false;
}

// 0x000c5710 VBTProxy::SetBTAudioEnabled
bool VBTProxy::SetBTAudioEnabled(uint8_t enable) {
    return SendCommand(BtMakeCommand(0x3c, &enable, 1));
}

// 0x000c491c VBTProxy::getA2dpUnableConnectedDeviceName
QString VBTProxy::GetA2dpUnableConnectedDeviceName() const {
    QMutexLocker lock(&m_mutex);
    return m_a2dp_unable_name;
}

void VBTProxy::SetA2dpUnableConnectedDeviceName(const QString& name) {
    QMutexLocker lock(&m_mutex);
    m_a2dp_unable_name = name;
}

// 0x000c66a4 VBTProxy::GetRejectingFlag
bool VBTProxy::GetRejectingFlag() const {
    QMutexLocker lock(&m_mutex);
    return m_rejecting_call;
}

// 0x000c66b4 VBTProxy::SetRejectingFlag
void VBTProxy::SetRejectingFlag(bool rejecting) {
    QMutexLocker lock(&m_mutex);
    m_rejecting_call = rejecting;
}

// 0x000c668c VBTProxy::SetAcceptingFlag
void VBTProxy::SetAcceptingFlag(bool accepting) {
    QMutexLocker lock(&m_mutex);
    m_accepting_call = accepting;
}

bool VBTProxy::SendSwDownloadMode(uint8_t mode) {
    const uint8_t msg[5] = {0xbd, 0x05, 0x01, 0x00, mode};
    return SendVmfMsg(msg, sizeof(msg));
}

// 0x000ca6b8 VBTProxy::RemoteSPPkeyParse
void VBTProxy::RemoteSPPkeyParse(const uint8_t* data) {
    if (VAppConnectProxy::Instance()->GetRegionMode() != 2 || VPowerProxy::Instance()->GetPowerState() == 7) return;
    if (data[0] == 0 && data[1] == 0x12 && (data[2] == 3 || data[2] == 4)) {
        VControlTask* control = VControlTask::Instance();
        if (control) control->PostVolumeKey(data[2] - 1, 1);
    }
}

// 0x000cb140 VBTProxy::RecieveVmfMsg
void VBTProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if ((grp == 0x1f || grp == 0x20) && sub == 0x86) {
        if (data && len >= 3) RemoteSPPkeyParse(data);
        return;
    }
    if ((grp == 0x1f || grp == 0x20) && sub == 0x1c && len >= 1) {
        if (VControlTask* control = VControlTask::Instance()) {
            control->PostBtRing(data[0] != 0);
        }
        return;
    }
    bool incoming = false;
    bool present = false;
    bool calls_changed = false;
    bool audio_lost = false;
    {
        QMutexLocker lock(&m_mutex);
        const bool was_incoming = m_state.IncomingCall() != 0;
        const bool was_present = m_state.CurrentCall() != 0;
        const bool had_audio = m_state.Connected(kBtProfileA2dp) != 0;
        if (!m_state.Apply(grp, sub, data, len) && !IsBrowseNotification(grp, sub) &&
            !IsConnectReply(grp, sub, data, len)) return;
        incoming = m_state.IncomingCall() != 0;
        present = m_state.CurrentCall() != 0;
        calls_changed = incoming != was_incoming || present != was_present;
        audio_lost = had_audio && !m_state.Connected(kBtProfileA2dp);
    }
    if (VControlTask* control = VControlTask::Instance()) {
        if (audio_lost) control->PostBtAudioLost();
        if (calls_changed) control->PostBtCallState(incoming, present);
    }
    log_simple("INFO", " ==== HMI ==== INFO: BT RX %02x:%02x length=%u", grp, sub, len);
    if ((grp == 0x1f || grp == 0x20) && (sub == 0x16 || sub == 0x3c)) RequestPairedDevices();
    VDisplayTask* display = VDisplayTask::Instance();
    if (display) display->PostBtSubsystemMsg(grp, sub, data, len);
}
