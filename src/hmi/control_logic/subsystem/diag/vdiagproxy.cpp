// Stock source: control_logic/subsystem/diag/vdiagproxy.cpp
#include "control_logic/subsystem/diag/vdiagproxy.h"

#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "display/vdisplaytask.h"
#include "service/osal/osal_api.h"

namespace {

// 0x0096c790 kGroups
const uint8_t kGroups[2] = {0x73, 0xa1};

// Stock MQB coding DTC query IDs (0x0042c0b4).
const uint8_t kMqbDtcIds[10] = {0x32, 0x33, 0x35, 0x36, 0x34, 0x38, 0xff, 0xff, 0xff, 0xc3};

VDiagProxy* g_diagProxy = 0;

} // namespace

// 0x001ff3f4 VDiagProxy::VDiagProxy
VDiagProxy::VDiagProxy()
    : m_adaptation(),
      m_parkingAid(false),
      m_mlCountryCode(1),
      m_diagMode(0),
      m_audioModeBackup(1),
      m_speakers(0),
      m_diagKeyStatus(0),
      m_diagBtStatus(0),
      m_eolTouchBlock(0),
      m_diagEtmStatus(1),
      m_factoryResetStatus(0),
      m_summerCoding(false),
      m_rvcDiagByte(3),
      m_thresholdHigh(0xff),
      m_speedLimit(0xff),
      m_speedHyst(0),
      m_speedLimit2(0xff),
      m_speedHyst2(0),
      m_btPairingSpeedLimit(0xff),
      m_btPairingSpeedHyst(0),
      m_factoryResetDone(0),
      m_logged(false) {
    m_eol.status = 0x0d;
    memset(&m_dispTest, 0, sizeof(m_dispTest));
    memset(m_buttonStatus, 0, sizeof(m_buttonStatus));
    memset(m_diagVersion, 0, sizeof(m_diagVersion));
}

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

void VDiagProxy::SendDiagResponse8(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    const uint8_t msg[8] = {0xa0, 0x01, 0x00, 0x04, a, b, c, d};
    OnResponesToDIAG(msg, sizeof(msg));
}

// 0x001fde24 VDiagProxy::SendDiagMqbCodingStatus
// Name is ours. TODO(phase4): track active DTC fault map (+0xf4) once fault
// reporting is ported; until then report clear (0x00) for each slot on MQB.
void VDiagProxy::SendDiagMqbCodingStatus() {
    if (VPowerProxy::Instance()->GetPlatformType() != 2) return;
    for (unsigned i = 0; i < sizeof(kMqbDtcIds); ++i) {
        SendDiagResponse8(0x73, 0x06, kMqbDtcIds[i], 0x00);
    }
}

// 0x001fe0c0 VDiagProxy::SendDiagButtonStatuses
// Name is ours.
void VDiagProxy::SendDiagButtonStatuses() {
    uint8_t copy[11];
    {
        QMutexLocker lock(&m_lock);
        memcpy(copy, m_buttonStatus, sizeof(copy));
    }
    for (unsigned i = 0; i < sizeof(copy); ++i) {
        if (copy[i] != 0) {
            const uint8_t msg[6] = {0x71, 0x0b, 0x00, 0x02, static_cast<uint8_t>(i), copy[i]};
            OnResponesToDIAG(msg, sizeof(msg));
        }
    }
}

// 0x001fc650 VDiagProxy::NotifyDiagReady
// Name is ours.
void VDiagProxy::NotifyDiagReady() {
    const uint8_t msg[6] = {0xa0, 0x07, 0x00, 0x02, 0x73, 0x13};
    OnResponesToDIAG(msg, sizeof(msg));
}

// 0x001fd174 VDiagProxy::GetSummerTimeCoding
bool VDiagProxy::GetSummerTimeCoding() const {
    QMutexLocker lock(&m_lock);
    return m_summerCoding;
}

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
    QMutexLocker lock(&m_lock);
    return m_parkingAid;
}

// 0x001fc6c8 VDiagProxy::GetSpeakerCount
uint8_t VDiagProxy::GetSpeakerCount() const {
    QMutexLocker lock(&m_lock);
    return m_speakers;
}

// 0x001fce34 VDiagProxy::GetDiagMode
uint8_t VDiagProxy::GetDiagMode() const {
    QMutexLocker lock(&m_lock);
    return m_diagMode;
}

// 0x001fce3c VDiagProxy::GetAudioModeBackup
uint8_t VDiagProxy::GetAudioModeBackup() const {
    QMutexLocker lock(&m_lock);
    return m_audioModeBackup;
}

// 0x001fce44 VDiagProxy::GetEolTouchBlock
uint8_t VDiagProxy::GetEolTouchBlock() const {
    QMutexLocker lock(&m_lock);
    return m_eolTouchBlock;
}

// 0x001fce4c VDiagProxy::GetDiagETMStatus
uint8_t VDiagProxy::GetDiagETMStatus() const {
    QMutexLocker lock(&m_lock);
    return m_diagEtmStatus;
}

// No origin tag: stock VDiagProxy::GetMlCountryCode (+0x05; outside Ghidra export).
uint8_t VDiagProxy::GetMlCountryCode() const {
    QMutexLocker lock(&m_lock);
    return m_mlCountryCode;
}

uint8_t VDiagProxy::GetDiagEolStatus() const {
    QMutexLocker lock(&m_lock);
    return m_eol.status;
}

uint8_t VDiagProxy::GetDiagKeyStatus() const {
    QMutexLocker lock(&m_lock);
    return m_diagKeyStatus;
}

DiagDisplayTestState VDiagProxy::GetDisplayTestState() const {
    QMutexLocker lock(&m_lock);
    return m_dispTest;
}

// 0x001fd408 VDiagProxy::GetDiagMQBDisplayTesttype
uint8_t VDiagProxy::GetDiagMQBDisplayTesttype() const {
    QMutexLocker lock(&m_lock);
    return m_dispTest.pattern;
}

// 0x001fdf4c VDiagProxy::ClearDiagDisplayTestStatus
void VDiagProxy::ClearDiagDisplayTestStatus() {
    {
        QMutexLocker lock(&m_lock);
        memset(&m_dispTest, 0, sizeof(m_dispTest));
    }
    if (VDisplayTask* task = VDisplayTask::Instance()) {
        task->PostDiagScreenTransition(0x59, false);
    }
}

// 0x001fdf74 VDiagProxy::DiagDisplayTestForMQBDiag
void VDiagProxy::DiagDisplayTestForMQBDiag(const uint8_t* data, uint16_t len) {
    if (!data || len < 4) return;
    const bool disp_ready = VPowerProxy::Instance()->IsHMIOn() == 1 &&
                            VPowerProxy::Instance()->GetTempProtect() == 0;
    DiagDisplayTestState next = {};
    bool ok = false;
    {
        QMutexLocker lock(&m_lock);
        next = m_dispTest;
        ok = DecodeDiagDisplayTestCmd(data, len, disp_ready, &next);
        if (ok || data[2] == 3) {
            m_dispTest = next;
        }
    }
    uint8_t resp[5] = {};
    BuildDiagEolResponse(data[0], data[1], static_cast<uint8_t>(ok ? 1 : 0), resp);
    OnResponesToDIAG(resp, sizeof(resp));
    if (VDisplayTask* task = VDisplayTask::Instance()) {
        if (next.show_screen_59) task->PostDiagScreenTransition(0x59, true);
        else if (next.close_screen_59) task->PostDiagScreenTransition(0x59, false);
    }
}

// No origin tag: stock VDiagProxy::GetDiagVersion (+0x100; outside Ghidra export).
void VDiagProxy::GetDiagVersion(uint8_t out[0x20]) const {
    if (!out) return;
    QMutexLocker lock(&m_lock);
    memcpy(out, m_diagVersion, sizeof(m_diagVersion));
}

// 0x001fdca4 VDiagProxy::GetSpeedLimit
uint8_t VDiagProxy::GetSpeedLimit() const {
    QMutexLocker lock(&m_lock);
    return m_speedLimit;
}

// 0x001fdcac VDiagProxy::GetSpeedHyst
uint8_t VDiagProxy::GetSpeedHyst() const {
    QMutexLocker lock(&m_lock);
    return m_speedHyst;
}

// 0x001fdcb4 VDiagProxy::GetSpeedLimit2
uint8_t VDiagProxy::GetSpeedLimit2() const {
    QMutexLocker lock(&m_lock);
    return m_speedLimit2;
}

// 0x001fdcbc VDiagProxy::GetSpeedHyst2
uint8_t VDiagProxy::GetSpeedHyst2() const {
    QMutexLocker lock(&m_lock);
    return m_speedHyst2;
}

// 0x001fdcc4 VDiagProxy::GetBtPairingSpeedLimit
uint8_t VDiagProxy::GetBtPairingSpeedLimit() const {
    QMutexLocker lock(&m_lock);
    return m_btPairingSpeedLimit;
}

// 0x001fdccc VDiagProxy::GetBtPairingSpeedHyst
uint8_t VDiagProxy::GetBtPairingSpeedHyst() const {
    QMutexLocker lock(&m_lock);
    return m_btPairingSpeedHyst;
}

uint8_t VDiagProxy::GetThresholdHigh() const {
    QMutexLocker lock(&m_lock);
    return m_thresholdHigh;
}

uint8_t VDiagProxy::GetRvcDiagByte() const {
    QMutexLocker lock(&m_lock);
    return m_rvcDiagByte;
}

uint8_t VDiagProxy::GetFactoryResetStatus() const {
    QMutexLocker lock(&m_lock);
    return m_factoryResetStatus;
}

uint8_t VDiagProxy::GetFactoryResetDone() const {
    QMutexLocker lock(&m_lock);
    return m_factoryResetDone;
}

// 0x001fe10c VDiagProxy::RecieveVmfMsg
// DEVIATION: validates payload lengths before reading and queues all display
// transitions via VDisplayTask / VDisplayProxy instead of touching VPageManager
// or QTimer directly from VmfThread.
void VDiagProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (!data) return;
    if (grp == 0xa1) {
        switch (sub) {
        case 0x01:
            SendDiagMqbCodingStatus();
            if (VDisplayTask* task = VDisplayTask::Instance()) {
                task->PostDiagTouchCheck();
            }
            SendDiagButtonStatuses();
            return;
        case 0x09:
            if (len < 1) return;
            {
                QMutexLocker lock(&m_lock);
                m_eolTouchBlock = data[0];
            }
            SendDiagResponse8(0x73, 0x06, 0x17, data[0]);
            return;
        case 0x0a: {
            uint8_t next = 0;
            if (!DecodeDiagEngineeringMode(grp, sub, data, len, &next)) return;
            QMutexLocker lock(&m_lock);
            m_diagEtmStatus = next;
            return;
        }
        case 0x0e:
            // MQB Diag_Provide_Coding (diag 0x13660) sends a0 1e <brand>.
            if ((len == 3 || len == 4) && data[0] == 0xa0 && data[1] == 0x1e) {
                VPSSProxy::Instance()->OnSendPSSWriteBTFriendlyNameRequest(data, 0);
                // DEVIATION: the emulator has no writable /dev/mtd5. Report the
                // same failure as stock 0x1fb9b8 without attempting a flash write.
                const uint8_t response[] = {0xa0, 0x1e, 0, 1, 1};
                OnResponesToDIAG(response, sizeof(response));
            }
            return;
        case 0x0f:
            ApplyAdaptation(grp, sub, data, len);
            if (VDisplayTask* task = VDisplayTask::Instance()) {
                task->PostDiagAdaptationRefresh();
            }
            return;
        case 0x10:
            if (len < 1) return;
            if (data[0] == 1) {
                const uint8_t backup = VAudioProxy::Instance()->GetAudioMode();
                QMutexLocker lock(&m_lock);
                m_audioModeBackup = backup;
                m_diagMode = data[0];
                return;
            }
            {
                QMutexLocker lock(&m_lock);
                m_diagMode = data[0];
            }
            return;
        case 0x11: {
            if (len < 2) return;
            DiagThresholdState th = {};
            if (len >= 6 && DecodeDiagThresholds(data, len, &th)) {
                {
                    QMutexLocker lock(&m_lock);
                    m_speedLimit = th.speed_limit;
                    m_speedHyst = th.speed_hyst;
                    m_speedLimit2 = th.carmenu_limit;
                    m_speedHyst2 = th.carmenu_hyst;
                    m_btPairingSpeedLimit = th.bt_limit;
                    m_btPairingSpeedHyst = th.bt_hyst;
                }
                SendDiagResponse8(0x73, 0x20, 0x0a, th.invalid ? 1 : 0);
                return;
            }
            QMutexLocker lock(&m_lock);
            m_speedLimit = data[0];
            m_speedHyst = data[1];
            if (len >= 5) m_btPairingSpeedLimit = data[4];
            return;
        }
        case 0x12: {
            if (len < 1) return;
            const uint8_t mapped = DiagMapRegionFromBrand(data[0]);
            const int mode = VAppConnectProxy::Instance()->GetRegionMode();
            const bool ok = ((mode == 0 || mode == 1) && mapped < 2) ||
                            (mode == 2 && (mapped == 0 || mapped == 2 || mapped == 3 || mapped == 4));
            if (ok) {
                VDisplayProxy* disp = VDisplayProxy::Instance();
                if (static_cast<uint8_t>(disp->GetRegion()) != mapped) {
                    disp->ApplyRegion(mapped);
                }
                SendDiagResponse8(0x73, 0x21, 0x0b, 0);
            } else {
                SendDiagResponse8(0x73, 0x21, 0x0b, 1);
            }
            return;
        }
        case 0x13:
            if (len < 4) return;
            {
                QMutexLocker lock(&m_lock);
                m_parkingAid = (data[3] & 0x0f) != 0;
            }
            return;
        case 0x14: {
            const uint16_t n = len > 0x20 ? 0x20 : len;
            QMutexLocker lock(&m_lock);
            memset(m_diagVersion, 0, sizeof(m_diagVersion));
            if (n > 0) memcpy(m_diagVersion, data, n);
            return;
        }
        case 0x15: {
            if (len < 1) return;
            const int mode = VAppConnectProxy::Instance()->GetRegionMode();
            const uint8_t code = DiagMapMlCountryCode(mode, data[0]);
            if (code != 0xff) {
                QMutexLocker lock(&m_lock);
                m_mlCountryCode = code;
            }
            return;
        }
        case 0x17:
            if (len < 1) return;
            {
                QMutexLocker lock(&m_lock);
                m_summerCoding = (data[0] == 1);
            }
            return;
        case 0x1a: {
            if (len < 1) return;
            uint8_t langs[5] = {};
            DecodeDiagMmiLangMask(data[0], langs);
            VDisplayProxy* disp = VDisplayProxy::Instance();
            for (uint8_t i = 0; i < 5; ++i) {
                disp->SetMmiLanguageEnabled(i, langs[i]);
            }
            uint8_t stored[5] = {};
            disp->GetMmiLanguageList(stored);
            VPSSProxy::Instance()->OnSendPSSWriteSystemMMILanguageListRequest(stored, 5);
            SendDiagResponse8(0x73, 0x21, 0x0c, 0);
            return;
        }
        case 0x1b:
            if (len < 1) return;
            log_simple("INFO", " ==== HMI ==== INFO: ############## DiagThresholdHighNotify %d", data[0]);
            printlog(3, "INFO", "control_logic/subsystem/diag/vdiagproxy.cpp", "RecieveVmfMsg", 600,
                     " ==== HMI ==== INFO: ############## DiagThresholdHighNotify %d", data[0]);
            {
                QMutexLocker lock(&m_lock);
                m_thresholdHigh = data[0];
            }
            return;
        case 0x1c:
            if (len < 1) return;
            {
                QMutexLocker lock(&m_lock);
                m_rvcDiagByte = data[0];
            }
            return;
        default:
            break;
        }
    } else if (grp == 0x73) {
        switch (sub) {
        case 0x02:
        case 0x03:
        case 0x0f:
            if (len < 2) return;
            {
                const int step = (sub == 0x02) ? 2 : (sub == 0x03) ? 3 : 4;
                uint8_t reply_status = 0;
                {
                    QMutexLocker lock(&m_lock);
                    reply_status = StepDiagEolStatus(step, &m_eol);
                }
                uint8_t resp[5] = {};
                BuildDiagEolResponse(data[0], data[1], reply_status, resp);
                OnResponesToDIAG(resp, sizeof(resp));
            }
            if (VDisplayTask* task = VDisplayTask::Instance()) {
                if (sub == 0x02) task->PostDiagScreenTransition(0x25, true);
                else if (sub == 0x0f) task->PostDiagScreenTransition(0x25, false);
            }
            return;
        case 0x13:
            if (len >= 1) {
                QMutexLocker lock(&m_lock);
                m_speakers = data[0];
            }
            return;
        case 0x14:
            if (len < 2) return;
            {
                uint8_t key_st = 0;
                uint8_t disp_st = 0;
                uint8_t bt_st = 0;
                {
                    QMutexLocker lock(&m_lock);
                    key_st = m_diagKeyStatus;
                    disp_st = m_dispTest.status;
                    bt_st = m_diagBtStatus;
                }
                uint8_t resp[6] = {};
                BuildDiagStatusResponse0x14(key_st, disp_st, bt_st, data[0], data[1], resp);
                OnResponesToDIAG(resp, sizeof(resp));
            }
            return;
        case 0x1a:
            DiagDisplayTestForMQBDiag(data, len);
            return;
        case 0x1b:
            if (len < 3) return;
            {
                const uint8_t cmd = data[2];
                if (cmd == 1) {
                    uint8_t ok = 0;
                    if (len >= 6 && data[3] == 4 && data[4] == 0 && data[5] == 0) {
                        QMutexLocker lock(&m_lock);
                        m_factoryResetStatus = 0xc0;
                        m_factoryResetDone = 1;
                        ok = 1;
                        // TODO(phase4): queue VControlTask::FactroyResetAll (0x00031764) off VmfThread.
                    }
                    const uint8_t resp[5] = {data[0], data[1], 0x00, 0x01, ok};
                    OnResponesToDIAG(resp, sizeof(resp));
                } else if (cmd == 2) {
                    {
                        QMutexLocker lock(&m_lock);
                        if (m_factoryResetStatus == 0xc0) m_factoryResetDone = 0;
                        m_factoryResetStatus = 0;
                    }
                    const uint8_t resp[5] = {data[0], data[1], 0x00, 0x01, 1};
                    OnResponesToDIAG(resp, sizeof(resp));
                } else if (cmd == 3) {
                    uint8_t st = 0;
                    uint8_t done = 0;
                    {
                        QMutexLocker lock(&m_lock);
                        st = m_factoryResetStatus;
                        done = m_factoryResetDone;
                    }
                    uint8_t resp[7] = {data[0], data[1], 0x00, 0x03, 3, 0, 0};
                    if (st == 0) {
                        resp[4] = 2;
                        resp[5] = done ? 0xff : 0;
                        resp[6] = done ? 0xff : 1;
                    } else if (st == 0x10) {
                        resp[4] = 2;
                        resp[5] = 0xff;
                        resp[6] = 0xff;
                    } else if (st == 0xc0) {
                        resp[4] = 1;
                        resp[5] = 0;
                        resp[6] = 1;
                    }
                    OnResponesToDIAG(resp, sizeof(resp));
                }
            }
            return;
        case 0x1c:
            if (len < 2) return;
            {
                uint8_t st = 0;
                {
                    QMutexLocker lock(&m_lock);
                    st = m_factoryResetStatus;
                }
                const uint8_t resp[5] = {data[0], data[1], 0x00, 0x01, st};
                OnResponesToDIAG(resp, sizeof(resp));
            }
            return;
        case 0x1d:
            if (len < 3) return;
            {
                uint8_t ok = 0;
                if (data[2] == 0) {
                    {
                        QMutexLocker lock(&m_lock);
                        m_diagBtStatus = 0;
                    }
                    VDisplayProxy::Instance()->RemovePage(0x07);
                    ok = 1;
                } else if (data[2] == 3) {
                    {
                        QMutexLocker lock(&m_lock);
                        m_diagBtStatus = 0xc0;
                    }
                    VBTProxy* bt = VBTProxy::Instance();
                    VPowerProxy* power = VPowerProxy::Instance();
                    VDisplayProxy* disp = VDisplayProxy::Instance();
                    if (bt->IsBtPowered() != 0 && power->IsAccOn()) {
                        disp->PushPage(0x07);
                    } else {
                        // TODO(phase4): set VPowerProxy +0x0a BT wake flag if added; follow 0x001ffff4 fallback.
                        if (bt->IsBtSearching() != 0) {
                            disp->PushPage(0x8e);
                            QMutexLocker lock(&m_lock);
                            m_diagBtStatus = 0;  // 0x001fdd60
                        } else if (!power->IsAccOn()) {
                            disp->ShowPopPage(0x51);
                            QMutexLocker lock(&m_lock);
                            m_diagBtStatus = 0;  // 0x001fdd60
                        } else {
                            // TODO(phase3i): check VCarPlayProxy active call state (0x0032d164) -> popup 0xa1.
                            disp->ShowPopPage(0x59);
                            bt->OnSetBTOnCmd();
                        }
                    }
                    {
                        QMutexLocker lock(&m_lock);
                        ok = (m_diagBtStatus == 0xc0) ? 1 : 0;
                    }
                }
                const uint8_t resp[5] = {data[0], data[1], 0x00, 0x01, ok};
                OnResponesToDIAG(resp, sizeof(resp));
            }
            return;
        default:
            break;
        }
    }
    ProxyLogUnhandledOnce(&m_logged, "VDiagProxy", grp, sub);
}
