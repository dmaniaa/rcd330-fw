// Stock source: control_logic/subsystem/diag/vdiagproxy.cpp
#include "control_logic/subsystem/diag/vdiagproxy.h"

#include <string.h>

#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "service/osal/osal_api.h"

namespace {

// 0x0096c790 kGroups
const uint8_t kGroups[2] = {0x73, 0xa1};

VDiagProxy* g_diagProxy = 0;

} // namespace

// TODO(phase3): stock member state.
// 0x001ff3f4 VDiagProxy::VDiagProxy
VDiagProxy::VDiagProxy()
    : m_summerCoding(false),
      m_adaptation(),
      m_parkingAid(false),
      m_speakers(0),
      m_diagMode(0),
      m_eolTouchBlock(0),
      m_speedLimit(0xff),
      m_speedHyst(0),
      m_btPairingSpeedLimit(0xff),
      m_logged(false) {}

// 0x001ffc10 VDiagProxy::Instance
VDiagProxy* VDiagProxy::Instance() {
    if (g_diagProxy == 0) {
        g_diagProxy = new VDiagProxy();
    }
    return g_diagProxy;
}

// 0x001fc6a4 VDiagProxy::Init
void VDiagProxy::Init() {
    RegisterVmfGroup(kGroups, sizeof(kGroups));
    NotifyDiagReady();
}

// 0x001fc340 VDiagProxy::OnResponesToDIAG
void VDiagProxy::OnResponesToDIAG(const uint8_t* buf, uint32_t len) {
    if (buf == 0 || len > 0x32) {
        log_simple("INFO", " ==== HMI ==== INFO: VDiagProxy: drop diag response (len %u)\n", len);
        return;
    }
    uint8_t msg[0x32];
    memset(msg, 0, sizeof(msg));
    memcpy(msg, buf, len);
    log_simple("INFO", " ==== HMI ==== INFO: VDiagProxy::OnResponesToDIAG %d %d %d %d %d %d %d %d %d", msg[0], msg[1],
               msg[2], msg[3], msg[4], msg[5], msg[6], msg[7], msg[8]);
    printlog(3, "INFO", "control_logic/subsystem/diag/vdiagproxy.cpp", "OnResponesToDIAG", 0x588,
             " ==== HMI ==== INFO: VDiagProxy::OnResponesToDIAG %d %d %d %d %d %d %d %d %d", msg[0], msg[1], msg[2],
             msg[3], msg[4], msg[5], msg[6], msg[7], msg[8]);
    SendVmfMsg(msg, len);
}

// 0x001fc650 VDiagProxy::NotifyDiagReady
// Name is ours.
void VDiagProxy::NotifyDiagReady() {
    const uint8_t msg[6] = {0xa0, 0x07, 0x00, 0x02, 0x73, 0x13};
    OnResponesToDIAG(msg, sizeof(msg));
}

// 0x001fd174 VDiagProxy::GetSummerTimeCoding
bool VDiagProxy::GetSummerTimeCoding() const { return m_summerCoding; }

// 0x001fd628 VDiagProxy::ApplyAdaptation
bool VDiagProxy::ApplyAdaptation(uint8_t group, uint8_t sub, const uint8_t* data, uint16_t len) {
    QMutexLocker lock(&m_adaptationLock);
    return DecodeCarAdaptation(group, sub, data, len, &m_adaptation);
}

// 0x001fceac VDiagProxy::GetTimeCoding
bool VDiagProxy::GetTimeCoding() const { return GetAdaptation().flags[0x14] & 1; }

bool VDiagProxy::AdaptationBit(unsigned idx, unsigned bit) const {
    if (idx >= sizeof(m_adaptation.flags) || bit >= 4) return false;
    return ((GetAdaptation().flags[idx] >> bit) & 1) != 0;
}

// 0x001fcebc VDiagProxy::GetUnitsCoding
bool VDiagProxy::GetUnitsCoding() const { return GetAdaptation().flags[0x17] & 1; }

// 0x001fdf44 VDiagProxy::HasParkingAid
bool VDiagProxy::HasParkingAid() const {
    return m_parkingAid;
}

// 0x001fc6c8 VDiagProxy::GetSpeakerCount
uint8_t VDiagProxy::GetSpeakerCount() const {
    return m_speakers;
}

// 0x001fce34 VDiagProxy::GetDiagMode
uint8_t VDiagProxy::GetDiagMode() const {
    return m_diagMode;
}

// 0x001fce44 VDiagProxy::GetEolTouchBlock
uint8_t VDiagProxy::GetEolTouchBlock() const {
    return m_eolTouchBlock;
}

// 0x001fdca4 VDiagProxy::GetSpeedLimit
uint8_t VDiagProxy::GetSpeedLimit() const {
    return m_speedLimit;
}

// 0x001fdcac VDiagProxy::GetSpeedHyst
uint8_t VDiagProxy::GetSpeedHyst() const {
    return m_speedHyst;
}

// 0x001fdcc4 VDiagProxy::GetBtPairingSpeedLimit
uint8_t VDiagProxy::GetBtPairingSpeedLimit() const {
    return m_btPairingSpeedLimit;
}

// TODO(phase3): remaining diagnostic selectors.
// 0x001fe10c VDiagProxy::RecieveVmfMsg
void VDiagProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (grp == 0xa1 && sub == 0x09 && data && len >= 1) {
        m_eolTouchBlock = data[0];
        return;
    }
    if (grp == 0xa1 && sub == 0x10 && data && len >= 1) {
        m_diagMode = data[0];
        return;
    }
    if (grp == 0xa1 && sub == 0x11 && data && len >= 2) {
        m_speedLimit = data[0];
        m_speedHyst = data[1];
        if (len >= 5) m_btPairingSpeedLimit = data[4];
        return;
    }
    // MQB Diag_Provide_Coding (diag 0x13660) sends a0 1e <brand>.
    // Stock clears the saved radio name before installing the boot logo.
    if (grp == 0xa1 && sub == 0x0e && data && (len == 3 || len == 4) &&
        data[0] == 0xa0 && data[1] == 0x1e) {
        VPSSProxy::Instance()->OnSendPSSWriteBTFriendlyNameRequest(data, 0);
        // DEVIATION: the emulator has no writable /dev/mtd5. Report the
        // same failure as stock 0x1fb9b8 without attempting a flash write.
        const uint8_t response[] = {0xa0, 0x1e, 0, 1, 1};
        OnResponesToDIAG(response, sizeof(response));
        return;
    }
    if (grp == 0xa1 && sub == 0x17 && data && len) {
        m_summerCoding = data[0] == 1;
        return;
    }
    if (grp == 0xa1 && sub == 0x0f) {
        ApplyAdaptation(grp, sub, data, len);
        return;
    }
    if (grp == 0xa1 && sub == 0x13 && data && len >= 4) {
        m_parkingAid = (data[3] & 15) != 0;
        return;
    }
    if (grp == 0x73 && sub == 0x13) {
        if (data && len) m_speakers = data[0];
        return;
    }
    ProxyLogUnhandledOnce(&m_logged, "VDiagProxy", grp, sub);
}
