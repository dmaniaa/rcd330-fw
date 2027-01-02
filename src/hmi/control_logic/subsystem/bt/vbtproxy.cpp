// Stock source: control_logic/subsystem/bt/vbtproxy.cpp
#include "control_logic/subsystem/bt/vbtproxy.h"

#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/page/base/pagemanager.h"
#include "display/vdisplaytask.h"
#include "service/osal/osal_api.h"

#include <stdio.h>
#include <string.h>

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

VBTProxy::VBTProxy()
    : m_coding(0),
      m_source_page(0),
      m_disconn_dev_result(0),
      m_disconn_dev_profile(0),
      m_disconn_remain_services(0),
      m_disconn_lost_service(0),
      m_dial_failed_status(0),
      m_reminder_enabled(true),
      m_abort_conn_dev_id(0),
      m_abort_conn_profile(0),
      m_conn_user_abort(false),
      m_rejecting_call(false),
      m_accepting_call(false),
      m_pin_required(false),
      m_serv_req_valid(false),
      m_profile_sel_no(0),
      m_connect_dev_id(0),
      m_connect_idx(0),
      m_connect_from(0),
      m_overwrite_pending(false),
      m_etm_auth_block(1),
      m_hf_service(0),
      m_roaming(false) {
    memset(m_serv_req_addr, 0, sizeof(m_serv_req_addr));
    memset(m_connecting_addr, 0, sizeof(m_connecting_addr));
    memset(m_operator_name, 0, sizeof(m_operator_name));
    memset(m_raw_call1, 0, sizeof(m_raw_call1));
    m_overwrite_req.index = 0;
    m_overwrite_req.from_page = 0;
    m_overwrite_req.keep_profile = 0;
    m_overwrite_active.index = 0;
    m_overwrite_active.from_page = 0;
    m_overwrite_active.keep_profile = 0;
}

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

// 0x000c0ea0 VBTProxy::OnBTSetSearchCancelCmd
bool VBTProxy::StopSearch() {
    if (!SendCommand(BtMakeCommand(4))) return false;
    QMutexLocker lock(&m_mutex);
    m_state.searching = false;
    return true;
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
            {
                QMutexLocker lock(&m_mutex);
                memcpy(m_connecting_addr, state.paired[i].address, sizeof(m_connecting_addr));
            }
            return SendCommand(BtConnectCommand(state.paired[i], profile));
        }
    }
    return false;
}

// 0x000c5710 VBTProxy::SetBTAudioEnabled
bool VBTProxy::SetBTAudioEnabled(uint8_t enable) {
    return SendCommand(BtMakeCommand(0x3c, &enable, 1));
}

// 0x000bf9c8 VBTProxy::OnSetBTOnCmd
void VBTProxy::OnSetBTOnCmd() {
    SendCommand(BtPowerCommand(true));
}

// 0x000bfa64 VBTProxy::OnSetBTOffCmd
void VBTProxy::OnSetBTOffCmd() {
    SendCommand(BtPowerCommand(false));
}

// 0x000bfcc0 VBTProxy::OnBTDisConnectCmd
void VBTProxy::OnBTDisConnectCmd(uint8_t dev_id, uint16_t service, uint8_t reason) {
    const uint8_t payload[4] = {
        dev_id,
        static_cast<uint8_t>(service >> 8),
        static_cast<uint8_t>(service & 0xff),
        reason
    };
    SendCommand(BtMakeCommand(0x09, payload, sizeof(payload)));
}

// 0x000c03d8 VBTProxy::OnBTReqDeletedDeviceListCmd
void VBTProxy::OnBTReqDeletedDeviceListCmd(uint8_t dev_id) {
    SendCommand(BtMakeCommand(0x10, &dev_id, 1));
}

// 0x000c1ae4 VBTProxy::OnBTPbDownloadAgainCmd
void VBTProxy::OnBTPbDownloadAgainCmd(uint8_t mode) {
    SendCommand(BtMakeCommand(0x35, &mode, 1));
}

// 0x000c1c28 VBTProxy::OnBTDelOneFavoriteCmd
void VBTProxy::OnBTDelOneFavoriteCmd(uint8_t index) {
    SendCommand(BtMakeCommand(0x38, &index, 1));
}

// 0x000c1cd4 VBTProxy::OnBTDelAllFavoritesCmd
void VBTProxy::OnBTDelAllFavoritesCmd() {
    SendCommand(BtMakeCommand(0x39));
}

// 0x000c1ea8 VBTProxy::OnBTDelOneProfileCmd
void VBTProxy::OnBTDelOneProfileCmd(uint32_t dev_id) {
    SendCommand(BtDeleteProfileCommand(dev_id));
}

// 0x000c1f54 VBTProxy::OnBTDelAllProfilesCmd
void VBTProxy::OnBTDelAllProfilesCmd() {
    SendCommand(BtMakeCommand(0x3b));
}

// 0x000c1674 VBTProxy::OnBTReqVoiceDialCmd
void VBTProxy::OnBTReqVoiceDialCmd() {
    SendCommand(BtMakeCommand(0x25));
}

// 0x000c21e8 VBTProxy::OnBTDeactiveVoiceDialCmd
void VBTProxy::OnBTDeactiveVoiceDialCmd() {
    SendCommand(BtMakeCommand(0x4d));
}

// 0x000c2a98 VBTProxy::IsReminderEnabled
bool VBTProxy::IsReminderEnabled() const {
    QMutexLocker lock(&m_mutex);
    return m_reminder_enabled;
}

// 0x000c2aa8 VBTProxy::SetReminderEnabled
void VBTProxy::SetReminderEnabled(bool enabled) {
    QMutexLocker lock(&m_mutex);
    m_reminder_enabled = enabled;
}

// 0x000c2d10 VBTProxy::IsVoiceAvailable
bool VBTProxy::IsVoiceAvailable() const {
    QMutexLocker lock(&m_mutex);
    return m_state.voice_available;
}

// 0x000c54ec VBTProxy::IsVoiceDialActive
bool VBTProxy::IsVoiceDialActive() const {
    QMutexLocker lock(&m_mutex);
    return m_state.voice_dial;
}

// 0x000c6aac VBTProxy::GetDailFailedNum
QString VBTProxy::GetDialFailedNum() const {
    QMutexLocker lock(&m_mutex);
    return m_dial_failed_num;
}

// 0x000c5ca4 VBTProxy::GetDialFailedStatus
uint8_t VBTProxy::GetDialFailedStatus() const {
    QMutexLocker lock(&m_mutex);
    return m_dial_failed_status;
}

// 0x000c5c94 VBTProxy::SetDialFailedStatus
void VBTProxy::SetDialFailedStatus(uint8_t status) {
    QMutexLocker lock(&m_mutex);
    m_dial_failed_status = status;
}

// 0x000c8944 VBTProxy::GetDisconnLostService
uint8_t VBTProxy::GetDisconnLostService() const {
    QMutexLocker lock(&m_mutex);
    return m_disconn_lost_service;
}

QString VBTProxy::GetHfpConnectedDevName() const {
    QMutexLocker lock(&m_mutex);
    if (const BtDevice* dev = m_state.Connected(kBtProfileHfp)) {
        return QString::fromUtf8(dev->name.c_str());
    }
    return QString();
}

// 0x000c2274 VBTProxy::OnBTCancelGetRemoteSDPCmd
void VBTProxy::OnBTCancelGetRemoteSDPCmd() {
    uint8_t addr[8];
    {
        QMutexLocker lock(&m_mutex);
        if (!m_serv_req_valid) return;
        memcpy(addr, m_serv_req_addr, sizeof(addr));
        m_serv_req_valid = false;
    }
    SendCommand(BtMakeCommand(0x47, addr, sizeof(addr)));
}

bool VBTProxy::HasServiceReqDevice() const {
    QMutexLocker lock(&m_mutex);
    return m_serv_req_valid;
}

// 0x000c94c8 VBTProxy::CommitOverwriteReq
void VBTProxy::CommitOverwriteReq() {
    QMutexLocker lock(&m_mutex);
    m_overwrite_active = m_overwrite_req;
    m_overwrite_pending = true;
}

// 0x000c2c00 VBTProxy::GetHfpConnectState
uint8_t VBTProxy::GetHfpConnectState() const {
    QMutexLocker lock(&m_mutex);
    return m_state.Connected(kBtProfileHfp) != 0 ? 1 : 0;
}

// 0x000c32d0 VBTProxy::IsBtPowered
uint8_t VBTProxy::IsBtPowered() const {
    QMutexLocker lock(&m_mutex);
    return m_state.powered ? 1 : 0;
}

// 0x000c35c0 VBTProxy::IsPinCodeRequired
uint8_t VBTProxy::IsPinCodeRequired() const {
    QMutexLocker lock(&m_mutex);
    return m_pin_required ? 1 : 0;
}

// 0x000c55cc VBTProxy::SetConnectFrom
void VBTProxy::SetConnectFrom(uint8_t dev_id, uint8_t idx, uint8_t from) {
    QMutexLocker lock(&m_mutex);
    m_connect_dev_id = dev_id;
    m_connect_idx = idx;
    m_connect_from = from;
}

// 0x000c5700 VBTProxy::GetConnectFrom
uint8_t VBTProxy::GetConnectFrom() const {
    QMutexLocker lock(&m_mutex);
    return m_connect_from;
}

bool VBTProxy::GetConnectCancelAddr(uint8_t from, uint8_t out_addr[8]) const {
    if (!out_addr) return false;
    QMutexLocker lock(&m_mutex);
    if (from == 7) {
        if (m_serv_req_valid) {
            memcpy(out_addr, m_serv_req_addr, 8);
            return true;
        }
    } else if (from == 0x67 || from == 0x50 || from == 0x6a) {
        const uint8_t target_id = m_abort_conn_dev_id != 0 ? m_abort_conn_dev_id : m_connect_dev_id;
        for (size_t i = 0; i < m_state.paired.size(); ++i) {
            if (m_state.paired[i].id == target_id) {
                memcpy(out_addr, m_state.paired[i].address, 8);
                return true;
            }
        }
    }
    for (int i = 0; i < 8; ++i) {
        if (m_connecting_addr[i] != 0) {
            memcpy(out_addr, m_connecting_addr, 8);
            return true;
        }
    }
    return false;
}

// 0x000c1fe0 VBTProxy::OnBTConnectCancelCmd
void VBTProxy::OnBTConnectCancelCmd(const uint8_t addr[8]) {
    if (!addr) return;
    {
        QMutexLocker lock(&m_mutex);
        if (memcmp(m_connecting_addr, addr, sizeof(m_connecting_addr)) == 0) {
            m_connect_dev_id = 0;
            m_connect_idx = 0xff;
            m_connect_from = 0;
            memset(m_connecting_addr, 0, sizeof(m_connecting_addr));
        }
    }
    SendCommand(BtMakeCommand(0x30, addr, 8));
}

// 0x000c6954 VBTProxy::GetProfileSelNo
uint16_t VBTProxy::GetProfileSelNo() const {
    QMutexLocker lock(&m_mutex);
    return m_profile_sel_no;
}

// 0x000c68dc VBTProxy::SetProfileSelNo
void VBTProxy::SetProfileSelNo(uint16_t sel_no) {
    QMutexLocker lock(&m_mutex);
    m_profile_sel_no = sel_no;
}

// 0x000c68d0 VBTProxy::GetOverwriteReqDevice
VBTProxy::OverwriteReq VBTProxy::GetOverwriteReqDevice() const {
    QMutexLocker lock(&m_mutex);
    return m_overwrite_req;
}

void VBTProxy::SetOverwriteReqDevice(const BtDevice& dev, uint8_t idx, uint8_t from, uint16_t keep_profile) {
    QMutexLocker lock(&m_mutex);
    m_overwrite_req.device = dev;
    m_overwrite_req.index = idx;
    m_overwrite_req.from_page = from;
    m_overwrite_req.keep_profile = keep_profile;
}

QString VBTProxy::GetPasskeyString() const {
    QMutexLocker lock(&m_mutex);
    if (m_state.passkey > 999999) return QString();
    char buf[16];
    snprintf(buf, sizeof(buf), "%06u", static_cast<unsigned>(m_state.passkey));
    return QString::fromAscii(buf);
}

QString VBTProxy::GetRemoteDeviceName() const {
    QMutexLocker lock(&m_mutex);
    return QString::fromUtf8(m_state.remote_device.name.c_str());
}

QString VBTProxy::GetServiceReqDeviceName() const {
    QMutexLocker lock(&m_mutex);
    return m_serv_req_name;
}

// 0x000c5880 VBTProxy::GetFailConnDevName
QString VBTProxy::GetFailConnDevName() const {
    QMutexLocker lock(&m_mutex);
    return m_fail_conn_dev_name;
}

// 0x000c5cb4 VBTProxy::GetPairStatusDevName
QString VBTProxy::GetPairStatusDevName() const {
    QMutexLocker lock(&m_mutex);
    return m_pair_status_name;
}

// 0x000c55f4 VBTProxy::GetBTRemoteDevName
QString VBTProxy::GetBTRemoteDevName() const {
    QMutexLocker lock(&m_mutex);
    return m_remote_dev_name;
}

// 0x000c3328 VBTProxy::GetSSPPairingDevName
QString VBTProxy::GetSSPPairingDevName() const {
    QMutexLocker lock(&m_mutex);
    return QString::fromUtf8(m_state.remote_device.name.c_str());
}

// 0x000c355c VBTProxy::GetDisConnDev
void VBTProxy::GetDisConnDev(uint32_t* result, uint16_t* profile, QString* name) const {
    QMutexLocker lock(&m_mutex);
    if (result) *result = m_disconn_dev_result;
    if (profile) *profile = m_disconn_dev_profile;
    if (name) *name = m_disconn_dev_name;
}

// 0x000c5974 VBTProxy::GetAbortBondDevName
QString VBTProxy::GetAbortBondDevName() const {
    QMutexLocker lock(&m_mutex);
    return m_serv_req_name;
}

// 0x000c5874 VBTProxy::GetAbortConnDev
void VBTProxy::GetAbortConnDev(uint16_t* profile, QString* name) const {
    QMutexLocker lock(&m_mutex);
    if (profile) *profile = m_abort_conn_profile;
    if (name) *name = m_abort_conn_name;
}

// 0x000ca124 VBTProxy::GetConnUserAbort
bool VBTProxy::GetConnUserAbort() const {
    QMutexLocker lock(&m_mutex);
    return m_conn_user_abort;
}

// 0x000ca12c VBTProxy::SetConnUserAbort
void VBTProxy::SetConnUserAbort(bool abort) {
    QMutexLocker lock(&m_mutex);
    m_conn_user_abort = abort;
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
    bool ssp_internal = false;
    bool hfp_connected = false;
    bool handled_popup_sub = false;
    if ((grp == 0x1f || grp == 0x20) && data) {
        if (sub == 0x3d && len >= 0x94) {
            QMutexLocker lock(&m_mutex);
            const uint8_t mode = data[4];
            if (mode == 1) {
                memcpy(m_serv_req_addr, data + 8, sizeof(m_serv_req_addr));
                m_serv_req_valid = true;
            } else if (mode == 0) {
                m_serv_req_valid = false;
            }
            const unsigned nlen = data[0x10] > 0x80 ? 0x80u : static_cast<unsigned>(data[0x10]);
            if (nlen > 0) {
                m_remote_dev_name = QString::fromUtf8(
                    reinterpret_cast<const char*>(data + 0x11), static_cast<int>(nlen));
            }
            handled_popup_sub = true;
        } else if (sub == 0x2d && len >= 1) {
            if (data[0] == 1 && len >= 5) {
                QMutexLocker lock(&m_mutex);
                m_abort_conn_dev_id = data[1];
                m_abort_conn_profile = static_cast<uint16_t>(data[2] | (data[3] << 8));
                const unsigned avail = static_cast<unsigned>(len - 5);
                unsigned nlen = data[4] > 0x80 ? 0x80u : static_cast<unsigned>(data[4]);
                if (nlen > avail) nlen = avail;
                m_abort_conn_name = nlen > 0
                    ? QString::fromUtf8(reinterpret_cast<const char*>(data + 5), static_cast<int>(nlen))
                    : QString();
            }
            handled_popup_sub = true;
        } else if (sub == 0x2b && len >= 2) {
            QMutexLocker lock(&m_mutex);
            if (data[1] > 0) {
                const unsigned avail = len > 2 ? static_cast<unsigned>(len - 2) : 0u;
                unsigned nlen = data[1] > 0x80 ? 0x80u : static_cast<unsigned>(data[1]);
                if (nlen > avail) nlen = avail;
                m_fail_conn_dev_name = QString::fromUtf8(reinterpret_cast<const char*>(data + 2),
                                                         static_cast<int>(nlen));
            }
            handled_popup_sub = true;
        } else if (sub == 0x08 && len >= 0x8c) {
            QMutexLocker lock(&m_mutex);
            m_disconn_dev_result = data[0] | (static_cast<uint32_t>(data[1]) << 8) |
                                   (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
            m_disconn_dev_profile = static_cast<uint16_t>(data[6] | (data[7] << 8));
            m_disconn_remain_services = static_cast<uint16_t>(data[8] | (data[9] << 8));
            const unsigned nlen = data[0x0b] > 0x80 ? 0x80u : static_cast<unsigned>(data[0x0b]);
            m_disconn_dev_name = nlen > 0
                ? QString::fromUtf8(reinterpret_cast<const char*>(data + 0x0c), static_cast<int>(nlen))
                : QString();
            if (m_disconn_dev_result == 0 && data[4] == 3 &&
                (m_disconn_remain_services == 0 || m_disconn_dev_profile == 2 || m_disconn_dev_profile == 8)) {
                m_disconn_lost_service = (m_disconn_remain_services == 0) ? 0
                                                                          : static_cast<uint8_t>(m_disconn_dev_profile);
            }
            if (m_disconn_dev_result != 0 || data[4] == 3) handled_popup_sub = true;
        } else if (sub == 0x07 && len >= 0x8c) {
            QMutexLocker lock(&m_mutex);
            const unsigned nlen = data[9] > 0x80 ? 0x80u : static_cast<unsigned>(data[9]);
            if (nlen > 0) {
                m_abort_conn_name = QString::fromUtf8(reinterpret_cast<const char*>(data + 10),
                                                      static_cast<int>(nlen));
            }
            handled_popup_sub = true;
        } else if (sub == 0x44 && len >= 1) {
            // Ensure voice-dial notifications (including data[0]==0 when voice_dial
            // was already false) always reach VDisplayTask::SubsystemNotifyMsgSlot.
            handled_popup_sub = true;
        } else if (sub == 0x48 && len >= 2) {
            QMutexLocker lock(&m_mutex);
            m_dial_failed_status = data[0];
            const unsigned avail = static_cast<unsigned>(len - 2);
            unsigned nlen = data[1];
            if (nlen > 0x1e) nlen = 0x1e;
            if (nlen > avail) nlen = avail;
            m_dial_failed_num = nlen > 0
                ? QString::fromUtf8(reinterpret_cast<const char*>(data + 2), static_cast<int>(nlen))
                : QString();
            handled_popup_sub = true;
        } else if (sub == 0x3c && len >= 0x90) {
            QMutexLocker lock(&m_mutex);
            const unsigned nlen = data[0x0d] > 0x80 ? 0x80u : static_cast<unsigned>(data[0x0d]);
            m_pair_status_name = nlen > 0
                ? QString::fromUtf8(reinterpret_cast<const char*>(data + 0x0e), static_cast<int>(nlen))
                : QString();
            handled_popup_sub = true;
        } else if (sub == 0x23 && len >= 1) {
            QMutexLocker lock(&m_mutex);
            m_hf_service = data[0];
            handled_popup_sub = true;
        } else if (sub == 0x24 && len >= 1) {
            QMutexLocker lock(&m_mutex);
            memset(m_operator_name, 0, sizeof(m_operator_name));
            unsigned nlen = data[0];
            if (nlen > 0x81) nlen = 0x81;
            const unsigned avail = len > 1 ? static_cast<unsigned>(len - 1) : 0u;
            if (nlen > avail) nlen = avail;
            if (nlen > 0) memcpy(m_operator_name, data + 1, nlen);
            handled_popup_sub = true;
        } else if (sub == 0x26 && len >= 1) {
            QMutexLocker lock(&m_mutex);
            m_roaming = data[0] != 0;
            handled_popup_sub = true;
        } else if (sub == 0x09 && len >= 1) {
            QMutexLocker lock(&m_mutex);
            memset(m_raw_call1, 0, sizeof(m_raw_call1));
            const unsigned n = len > 0xf8 ? 0xf8u : static_cast<unsigned>(len);
            memcpy(m_raw_call1, data, n);
            handled_popup_sub = true;
        } else if (sub == 0x02 || sub == 0x03 || sub == 0x15 || sub == 0x16 || sub == 0x4f) {
            handled_popup_sub = true;
        } else if (sub == 0x37 || sub == 0x13 || sub == 0x14 || sub == 0x27 || sub == 0x44 || sub == 0x4b ||
                   sub == 0x56) {
            handled_popup_sub = true;
        }
    }
    {
        QMutexLocker lock(&m_mutex);
        const bool was_incoming = m_state.IncomingCall() != 0;
        const bool was_present = m_state.CurrentCall() != 0;
        const bool had_audio = m_state.Connected(kBtProfileA2dp) != 0;
        if (!m_state.Apply(grp, sub, data, len) && !IsBrowseNotification(grp, sub) &&
            !IsConnectReply(grp, sub, data, len) && !handled_popup_sub) return;
        incoming = m_state.IncomingCall() != 0;
        present = m_state.CurrentCall() != 0;
        calls_changed = incoming != was_incoming || present != was_present;
        audio_lost = had_audio && !m_state.Connected(kBtProfileA2dp);
        hfp_connected = m_state.Connected(kBtProfileHfp) != 0;
        if ((grp == 0x1f || grp == 0x20) && sub == 5 && len >= 0x90) {
            bool any_nonzero = false;
            for (int i = 0; i < 8; ++i) {
                if (m_connecting_addr[i] != 0) any_nonzero = true;
            }
            ssp_internal = any_nonzero && memcmp(m_connecting_addr, data + 4, 8) == 0;
        }
    }
    if (VControlTask* control = VControlTask::Instance()) {
        if (audio_lost) control->PostBtAudioLost();
        if (calls_changed) control->PostBtCallState(incoming, present);
    }
    if ((grp == 0x1f || grp == 0x20) && data) {
        VDisplayProxy* disp = VDisplayProxy::Instance();
        if (sub == 5 && len >= 0x90) {
            disp->ShowPopPage(ssp_internal ? 0x43 : 0x47);
        } else if (sub == 6) {
            if (disp->GetPopPageState(0x59) == 1) disp->ClosePage(0x59);
        } else if (sub == 7 && len >= 0x8c) {
            const uint16_t req_svc = static_cast<uint16_t>(data[4] | (data[5] << 8));
            const uint16_t conn_svc = static_cast<uint16_t>(data[6] | (data[7] << 8));
            uint8_t batt = 0xff;
            {
                QMutexLocker lock(&m_mutex);
                batt = m_state.battery;
            }
            if ((req_svc & 2) && (conn_svc & 2) && batt == 0) {
                disp->ShowPopPage(0x4e);
            }
        } else if (sub == 8) {
            if (disp->GetPopPageState(0x49) == 1) disp->ForceClosePage(0x49);
            const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, false, false, false);
            if (alert != 0) {
                disp->ShowPopPage(alert);
            } else {
                if (len >= 0x8c) {
                    const uint32_t res = data[0] | (static_cast<uint32_t>(data[1]) << 8) |
                                         (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
                    const uint16_t disconn_svc = static_cast<uint16_t>(data[6] | (data[7] << 8));
                    const uint16_t remain_svc = static_cast<uint16_t>(data[8] | (data[9] << 8));
                    if (res == 0 && data[4] == 3 &&
                        (remain_svc == 0 || disconn_svc == 2 || disconn_svc == 8)) {
                        disp->ShowPopPage(0x52);
                    }
                }
                OverwriteReq pending;
                bool do_reconnect = false;
                {
                    QMutexLocker lock(&m_mutex);
                    if (m_overwrite_pending) {
                        pending = m_overwrite_active;
                        m_overwrite_pending = false;
                        do_reconnect = true;
                    }
                }
                if (do_reconnect && pending.device.id != 0) {
                    const uint16_t prof = (pending.from_page == 'j') ? kBtProfileHfp : kBtProfileAvrcp;
                    RequestConnect(pending.device.id, prof);
                }
            }
        } else if (sub == 0x13 && len >= 1) {
            const bool wait59 = disp->GetPopPageState(0x59) == 1;
            const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, wait59, false, false);
            if (alert != 0) {
                disp->ClosePage(0x59);
                disp->ShowPopPage(alert);
            }
        } else if (sub == 0x14 && len >= 1) {
            const bool wait59 = disp->GetPopPageState(0x59) == 1;
            const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, wait59, false, false);
            if (alert != 0) {
                disp->ForceClosePage(0x59);
                disp->ShowPopPage(alert);
            }
        } else if (sub == 0x27 && len >= 1) {
            if (data[0] == 0) {
                if (hfp_connected) disp->ShowPopPage(0x4e);
            } else {
                disp->ClosePage(0x4e);
            }
        } else if (sub == 0x2b && len >= 2) {
            if (disp->GetPopPageState(0x57) == 1) disp->ForceClosePage(0x57);
            const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, false, false, false);
            if (alert != 0) disp->ShowPopPage(alert);
        } else if (sub == 0x2d && len >= 1 && data[0] != 1) {
            const bool conn57 = disp->GetPopPageState(0x57) == 1;
            bool user_abort = false;
            bool has_abort_name = false;
            {
                QMutexLocker lock(&m_mutex);
                if (conn57) {
                    user_abort = m_conn_user_abort;
                    m_conn_user_abort = false;
                }
                has_abort_name = !m_abort_conn_name.isEmpty();
            }
            if (conn57) {
                disp->ForceClosePage(0x57);
                const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, false, conn57, user_abort);
                if (alert != 0) disp->ShowPopPage(alert);
            }
            if (hfp_connected && disp->GetPopPageState(0x30) != 1 && has_abort_name) {
                disp->ShowPopPage(0x30);
            }
        } else if (sub == 0x37 && len >= 10) {
            const uint32_t res = data[0] | (static_cast<uint32_t>(data[1]) << 8) |
                                 (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
            if (data[9] & 2) {
                if (res == 0) disp->ShowPopPage(0x50);
                else if (hfp_connected) disp->ShowPopPage(0x44);
            }
        } else if (sub == 0x48 && len >= 2) {
            disp->ShowPopPage(0x27);
        } else if (sub == 0x56 && len >= 6) {
            if (data[0] == 0) disp->ShowPopPage(0x5b);
        } else if (sub == 0x3c && len >= 0x90) {
            {
                QMutexLocker lock(&m_mutex);
                if (memcmp(m_connecting_addr, data + 4, sizeof(m_connecting_addr)) == 0) {
                    memset(m_connecting_addr, 0, sizeof(m_connecting_addr));
                }
            }
            if (!VPageManager::Instance()->HasScreenEntry(0x88)) {
                const uint32_t st = data[0] | (static_cast<uint32_t>(data[1]) << 8) |
                                    (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
                if (st == 0) {
                    if (disp->GetPopPageState(0x54) == 1) disp->ForceClosePage(0x54);
                    if (data[0x0c] == 2) disp->ShowPopPage(0x4f);
                } else if (st == 4 || st == 0x0e) {
                    if (disp->GetPopPageState(0x47) == 1) disp->ClosePage(0x47);
                    if (disp->GetPopPageState(0x43) == 1) disp->ClosePage(0x43);
                    if (disp->GetPopPageState(0x54) == 1) disp->ForceClosePage(0x54);
                    if (st == 4 && disp->GetPopPageState(0x57) == 1) disp->ForceClosePage(0x57);
                    const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, false, false, false);
                    if (alert != 0) disp->ShowPopPage(alert);
                }
            }
        } else if (sub == 0x3d && len >= 0x94) {
            const uint32_t st = data[0] | (static_cast<uint32_t>(data[1]) << 8) |
                                (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
            const uint8_t mode = data[4];
            if (st == 0 && mode == 1) {
                disp->ShowPopPage(0x58);
            } else if (mode == 0) {
                disp->ClosePage(0x58);
                const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, false, false, false);
                if (alert != 0) disp->ShowPopPage(alert);
            }
        } else if (sub == 0x3e) {
            const bool wait59 = disp->GetPopPageState(0x59) == 1;
            const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, wait59, false, false);
            if (alert != 0) {
                disp->ForceClosePage(0x59);
                disp->ShowPopPage(alert);
            } else if (wait59) {
                disp->ClosePage(0x59);
            }
            if (disp->GetPopPageState(0x46) == 1) disp->ForceClosePage(0x46);
            if (disp->GetPopPageState(0x45) == 1) disp->ForceClosePage(0x45);
        } else if (sub == 0x4b && len >= 6) {
            const uint8_t alert = BtAlertPopupForVmf(grp, sub, data, len, false, false, false);
            if (alert != 0) disp->ShowPopPage(alert);
        }
    }
    log_simple("INFO", " ==== HMI ==== INFO: BT RX %02x:%02x length=%u", grp, sub, len);
    if ((grp == 0x1f || grp == 0x20) && (sub == 0x16 || sub == 0x3c)) RequestPairedDevices();
    VDisplayTask* display = VDisplayTask::Instance();
    if (display) display->PostBtSubsystemMsg(grp, sub, data, len);
}

// 0x000c60dc VBTProxy::onSetEtmAuthBlockCmd
void VBTProxy::onSetEtmAuthBlockCmd(uint8_t enable) {
    const uint8_t val = static_cast<uint8_t>(enable ? 1 : 0);
    {
        QMutexLocker lock(&m_mutex);
        m_etm_auth_block = val;
    }
    const uint8_t msg[5] = {0x1e, 0x4a, 0x00, 0x01, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000c6050 VBTProxy::onGetEtmErrorLogCmd
void VBTProxy::onGetEtmErrorLogCmd() {
    const uint8_t msg[4] = {0x1e, 0x49, 0x00, 0x00};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000c61c0 VBTProxy::GetEtmAuthBlock
uint8_t VBTProxy::GetEtmAuthBlock() const {
    QMutexLocker lock(&m_mutex);
    return m_etm_auth_block;
}

// 0x000c2b08 VBTProxy::GetBTPairedDeviceNum
uint8_t VBTProxy::GetBTPairedDeviceNum() const {
    QMutexLocker lock(&m_mutex);
    return static_cast<uint8_t>(m_state.paired.size());
}

// 0x000c23e4 VBTProxy::GetBTPhoneConnectDevname
uint8_t VBTProxy::GetBTPhoneConnectDevname(char out[100]) const {
    if (!out) return 0;
    QMutexLocker lock(&m_mutex);
    out[0] = '\0';
    const BtDevice* dev = m_state.Connected(kBtProfileHfp);
    if (!dev) return 0;
    const size_t n = dev->name.size() < 99 ? dev->name.size() : 99;
    memcpy(out, dev->name.data(), n);
    out[n] = '\0';
    return static_cast<uint8_t>(n);
}

// 0x000c5d48 VBTProxy::GetConnectedProfileCount
uint8_t VBTProxy::GetConnectedProfileCount() const {
    QMutexLocker lock(&m_mutex);
    const BtDevice* hfp = m_state.Connected(kBtProfileHfp);
    if (!hfp) return 0;
    for (size_t i = 0; i < m_state.paired.size() && i < 5; ++i) {
        if (m_state.paired[i].id == hfp->id) {
            const uint16_t svc = m_state.paired[i].services;
            uint8_t count = 0;
            if (svc & 0x02) ++count;
            if (svc & 0x04) ++count;
            if (svc & 0x08) ++count;
            if (svc & 0x100) ++count;
            if (svc & 0x10) ++count;
            if (svc & 0x01) ++count;
            return count;
        }
    }
    return 0;
}

// 0x000c5e1c VBTProxy::GetOperatorString
QString VBTProxy::GetOperatorString() const {
    QMutexLocker lock(&m_mutex);
    return QString::fromAscii(EtmBtOperatorString(m_roaming, m_hf_service, m_operator_name));
}

// 0x000c2fd8 VBTProxy::GetBtBattery
uint8_t VBTProxy::GetBtBattery() const {
    QMutexLocker lock(&m_mutex);
    return m_state.battery;
}

// 0x000c5cd0 VBTProxy::GetRawCall1
void VBTProxy::GetRawCall1(uint8_t out[0xf8]) const {
    if (!out) return;
    QMutexLocker lock(&m_mutex);
    memcpy(out, m_raw_call1, sizeof(m_raw_call1));
}

// 0x000c2adc VBTProxy::GetConnectedServices
uint32_t VBTProxy::GetConnectedServices() const {
    QMutexLocker lock(&m_mutex);
    return m_state.connected[0].services;
}

// 0x000c3494 VBTProxy::GetPairedList
int VBTProxy::GetPairedList(BtDevice out[5]) const {
    if (!out) return 0;
    QMutexLocker lock(&m_mutex);
    int n = static_cast<int>(m_state.paired.size());
    if (n > 5) n = 5;
    for (int i = 0; i < n; ++i) {
        out[i] = m_state.paired[i];
    }
    return n;
}

// 0x000c4760 VBTProxy::IsPairedDeviceConnected
bool VBTProxy::IsPairedDeviceConnected(int index) const {
    QMutexLocker lock(&m_mutex);
    if (index < 0 || index >= 5 || static_cast<size_t>(index) >= m_state.paired.size()) return false;
    const uint8_t id = m_state.paired[index].id;
    if (id == 0) return false;
    if (m_state.connected[0].id == id && (m_state.connected[0].services & kBtProfileHfp)) return true;
    if (m_state.connected[1].id == id && (m_state.connected[1].services & kBtProfileHfp)) return true;
    return false;
}

// 0x000c61d0 VBTProxy::IsAvrcpConnected
bool VBTProxy::IsAvrcpConnected() const {
    QMutexLocker lock(&m_mutex);
    return m_state.avrcp != 0;
}
