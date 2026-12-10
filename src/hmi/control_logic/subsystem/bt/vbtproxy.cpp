// Stock source: control_logic/subsystem/bt/vbtproxy.cpp
#include "control_logic/subsystem/bt/vbtproxy.h"

#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "service/osal/osal_api.h"

namespace {

const char kFile[] = "control_logic/subsystem/bt/vbtproxy.cpp";
const uint8_t kGroups[4] = {0x20, 0x1f, 0x27, 0x26};
VBTProxy* g_btProxy = 0;

} // namespace

VBTProxy::VBTProxy() : m_logged(false), m_source_page(0) {}

// 0x000bf734 VBTProxy::Instance
VBTProxy* VBTProxy::Instance() {
    if (!g_btProxy) g_btProxy = new VBTProxy();
    return g_btProxy;
}

// 0x000bf780 VBTProxy::Init
void VBTProxy::Init() {
    RegisterVmfGroup(kGroups, sizeof(kGroups));
}

// Phase 3b picker surface: Bluetooth always reads as off / disconnected with
// no paired devices.
// TODO(phase3c): full VBTProxy (BT VMF state, paired-device list, A2DP).

// Stock printlog name: IsA2dpAvailable (reads +0x2daa).
// 0x000c2b90 VBTProxy::GetA2dpConnectState
uint8_t VBTProxy::GetA2dpConnectState() const {
    return 0;
}

// Stock reads +0x2bf1.
// 0x000c32e0 VBTProxy::GetBtPowerState
uint8_t VBTProxy::GetBtPowerState() const {
    return 0;
}

// MQB also requires the Bluetooth configuration flags from PSS block 0x50.
// 0x000c89a8 VBTProxy::IsBtFunctionAvailable
bool VBTProxy::IsBtFunctionAvailable() const {
    VPowerProxy* power = VPowerProxy::Instance();
    if ((power->GetBtCodingFlags() & 1) == 0) return false;
    return power->GetPlatformType() != 2 || VPSSProxy::Instance()->IsBtConfiguredForMqb();
}

// 0x000c5d2c VBTProxy::IsBtSearching
uint8_t VBTProxy::IsBtSearching() const {
    return 0;
}

// 0x000c5d0c VBTProxy::IsBtPairing
uint8_t VBTProxy::IsBtPairing() const {
    return 0;
}

// Stock counts the paired devices (+0x2bec) whose service mask (+0x2e5a,
// stride 0x13c) has an audio bit (0x0c), logging each.
// 0x000c4cd8 VBTProxy::GetPairedBtAudioListNum
int VBTProxy::GetPairedBtAudioListNum() const {
    const int paired = 0;
    log_simple("INFO", " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    printlog(3, "INFO", kFile, "getPairedBtAudioListNum", 0x27d6,
             " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    return 0;
}

// Stock returns the name (+0x2dd9) of the index-th audio device.
// 0x000c4dcc VBTProxy::GetPairedBtAudioListName
QString VBTProxy::GetPairedBtAudioListName(int index) const {
    (void)index;
    const int paired = 0;
    log_simple("INFO", " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    printlog(3, "INFO", kFile, "getPairedBTAuidoListName", 0x27ee,
             " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    return QString();
}

// 0x000c4f30 VBTProxy::GetPairedBtAudioListDevid
uint8_t VBTProxy::GetPairedBtAudioListDevid(int index) const {
    (void)index;
    const int paired = 0;
    log_simple("INFO", " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    printlog(3, "INFO", kFile, "getPairedBtAudioListDevid", 0x2816,
             " ==== HMI ==== INFO: [BT PROXY ]getPairedBtAudioListNum m_pairedDeviceNum = %d", paired);
    return 0;
}

// Stock: the A2DP device id of whichever connection slot (+0x35cc / +0x3664)
// has the A2DP bit.
// 0x000c5830 VBTProxy::GetConnectedA2dpDevid
uint16_t VBTProxy::GetConnectedA2dpDevid() const {
    return 0;
}

// Stock reads +0x2daa, as GetA2dpConnectState.
// 0x000c5980 VBTProxy::IsA2dpConnected
uint8_t VBTProxy::IsA2dpConnected() const {
    return 0;
}

// Stock reads +0x2bee.
// 0x000c579c VBTProxy::IsBtReady
uint8_t VBTProxy::IsBtReady() const {
    return 0;
}

// 0x000c67b8 VBTProxy::SetBtSourcePage
void VBTProxy::SetBtSourcePage(uint8_t screen) {
    m_source_page = screen;
}

// 0x000cb140 VBTProxy::RecieveVmfMsg
void VBTProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t*, uint16_t) {
    ProxyLogUnhandledOnce(&m_logged, "VBTProxy", grp, sub);
}
