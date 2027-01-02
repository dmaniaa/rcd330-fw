// Stock source: control_logic/subsystem/bap/vbapproxy.cpp
#include "control_logic/subsystem/bap/vbapproxy.h"

#include <string.h>
#include <time.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/page/base/pagemanager.h"
#include "display/vdisplaytask.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "service/osal/osal_api.h"

namespace {

// 0x0096997c kBapGroups
const uint8_t kBapGroups[3] = {0x70, 0x7b, 0xa2};

const uint8_t kGrpBapEnv = 0xa2;
const uint8_t kEnvStatus = 0x05;
const uint8_t kCarInfo = 0x06;

// Sensor ids main() requests at boot, in stock order (0x000b70b0).
const uint8_t kBootSensorIds[10] = {0x40, 0x5c, 0x58, 0x59, 0x5a, 0x5b, 0x3c, 0x3d, 0x3e, 0x3f};

VBAPProxy* g_bapProxy = 0;

} // namespace

// 0x000af434 VBAPProxy::VBAPProxy
VBAPProxy::VBAPProxy() : m_car(), m_savedTrip(0), m_persAction(0), m_persTargetUser(1), m_env_p0(0), m_env_p6(0), m_cl_s(0), m_cl_15(0), m_cl_58(0), m_cl_58d(0), m_cl_58s(0), m_country_valid(0), m_country(0), m_keys_enabled(false), m_logged(false), m_bapStopped(true), m_bapAckRetries(0), m_fsgChanged(false), m_eolTestType(0), m_eolLcdStyle(0), m_eolPattern(0), m_eolGestureMode(0), m_apsActive(0) {
    memset(m_date, 0, sizeof(m_date));
    m_batteryWarn.warn1 = 0;
    m_batteryWarn.warn2 = 0;
    m_batteryWarn.last_ign = 0;
    for (unsigned i = 0; i < 6; ++i) m_units[i] = 0;
    m_car.range = 0xffff;
    m_car.secondaryRange = 0xffff;
    m_car.rangeUnit = 0xff;
    m_car.rangeStatus = 0xff;
    // Climate defaults (0x000af434)
    m_car.climMaster = 1;
    m_car.climSwHeater[2] = 1;
    m_car.climSwHeaterLevel = 1;
    m_car.climatronicMode = 1;
    m_car.climParkDuration = 0x1e;
    m_car.climLastCmd[0] = 0;
    for (int i = 1; i < 5; ++i) m_car.climLastCmd[i] = 0x0f;
    for (int i = 0; i < 3; ++i) {
        m_car.climTimers[i].hour = 8;
        m_car.climTimers[i].weekday = 1;
    }
    // OPS / PDC defaults (0x000af434)
    m_car.pdcFrontVol = 1;
    m_car.pdcFrontFreq = 1;
    m_car.pdcRearVol = 1;
    m_car.pdcRearFreq = 1;
    memset(m_car.opsDist, 0xff, sizeof(m_car.opsDist));
    memset(m_car.opsStat, 0xff, sizeof(m_car.opsStat));
    for (int i = 0; i < 4; ++i) m_pdcPending[i] = 0;
    m_env.temp_half_c = 0;
    m_env.unit_f = 0;
    m_env.invalid = true;
    m_env.night_mode = false;
}

// 0x000afb84 VBAPProxy::Instance
VBAPProxy* VBAPProxy::Instance() {
    if (g_bapProxy == 0) {
        g_bapProxy = new VBAPProxy();
    }
    return g_bapProxy;
}

// 0x000afbd0 VBAPProxy::Init
void VBAPProxy::Init() {
    RegisterVmfGroup(kBapGroups, sizeof(kBapGroups));
}

// 0x000b2c00 VBAPProxy::OnSetBAPSetLanguage
void VBAPProxy::OnSetBAPSetLanguage(uint8_t code) {
    const uint8_t msg[] = {0x8f, 0x24, 0, 2, 0x19, code};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b61ac VBAPProxy::OnSetBAPInfo
void VBAPProxy::OnSetBAPInfo(uint8_t id) {
    const bool sensor = (id >= 0x3c && id <= 0x40) || (id >= 0x58 && id <= 0x5c);
    if (!sensor) {
        return;
    }
    const uint8_t msg[6] = {0x8f, 0x24, 0x00, 0x02, id, 0x00};
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSetBAPSensorSpace");
    printlog(3, "INFO", "control_logic/subsystem/bap/vbapproxy.cpp", "OnSetBAPInfo", 0x2482,
             " ==== HMI ==== INFO: VBAPProxy::OnSetBAPSensorSpace");
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b9854 VBAPProxy::OnSendNetworkHMIStartUp
void VBAPProxy::OnSendNetworkHMIStartUp() {
    const uint8_t msg[] = {0x8f, 0x30, 0, 1, 1};
    SendVmfMsg(msg, sizeof(msg));
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSendNetworkHMIStartUp");
}

// 0x000b2270 VBAPProxy::OnSetBAPHMIStartUp
// Include the caller's guard at 0x000b8208. Repeated RUN reports are common.
void VBAPProxy::OnSetBAPHMIStartUp() {
    if (!m_bapStopped) return;
    m_bapStopped = false;
    __sync_lock_test_and_set(&m_bapAckRetries, 0);
    SendBapPowerRequest(true);
    VControlTask::Instance()->SetBapAckTimer(200, true);
}

// 0x000b2310 VBAPProxy::OnSetBAPHMIShutDown
void VBAPProxy::OnSetBAPHMIShutDown() {
    m_bapStopped = true;
    __sync_lock_test_and_set(&m_bapAckRetries, 0);
    SendBapPowerRequest(false);
    VControlTask::Instance()->SetBapAckTimer(200, false);
}

// Shared sender for the initial message and the control task's 200 ms retry.
void VBAPProxy::SendBapPowerRequest(bool startup) {
    const uint8_t msg[] = {0x8f, 0x24, 0, 1, static_cast<uint8_t>(startup ? 0x57 : 0x72)};
    if (startup) log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSetBAPHMIStartUp");
    // DEVIATION: cap unacknowledged retries on PQ (where VIP never sends BAP ack 0x69)
    // so the 200 ms timer does not flood opt/vgw and opt/vmf during slow QEMU boots.
    if (!SendVmfMsg(msg, sizeof(msg)) || __sync_add_and_fetch(&m_bapAckRetries, 1) >= 10) {
        VControlTask::Instance()->SetBapAckTimer(0, false);
    }
}

// 0x000b70b0 VBAPProxy::RequestSensorInfo
// Name is ours.
void VBAPProxy::RequestSensorInfo() {
    for (unsigned i = 0; i < sizeof(kBootSensorIds); ++i) {
        OnSetBAPInfo(kBootSensorIds[i]);
    }
}

// 0x000b1fd4 VBAPProxy::GetVehicleCountry
// Name is ours.
uint8_t VBAPProxy::GetVehicleCountry() const {
    return m_country_valid == 1 ? m_country : 0;
}

// 0x000b27f4 VBAPProxy::SetUnit
// DEVIATION: share the send path with 0xb2894, 0xb2930, 0xb29d0 and 0xb2a70.
void VBAPProxy::SetUnit(unsigned row, uint8_t code) {
    const uint8_t commands[] = {3,3,2,5,6,4};
    const uint8_t counts[] = {2,2,2,3,4,3};
    if (row >= 6 || code >= counts[row]) return;
    QMutexLocker lock(&m_unitLock);
    m_units[row] = code;
    const uint8_t msg[] = {0x8f,0x24,0,(uint8_t)(row < 2 ? 3 : 2),commands[row],
                           row < 2 ? m_units[0] : code,m_units[1]};
    lock.unlock();
    SendVmfMsg(msg, row < 2 ? 7 : 6);
}

// 0x000b7614 VBAPProxy::OnGetBapVersionInfo
void VBAPProxy::OnGetBapVersionInfo() {
    const uint8_t id = VPowerProxy::Instance()->GetPlatformType() == 2 ? 0x69 : 0x68;
    const uint8_t msg[] = {0x8f, 0x24, 0, 1, id};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b3588 VBAPProxy::OnSetBAPResetDriveData
void VBAPProxy::OnSetBAPResetDriveData(uint8_t which) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x34, which};
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSetBAPResetDriveData");
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b36c8 VBAPProxy::OnSetBAPCurConsume
// DEVIATION: shares the 0x29 / 0x2c / 0x2d senders (0x000b36c8..0x000b3f18) across all 11 MFA toggles.
void VBAPProxy::OnSetBAPMfaOption(int index, uint8_t value) {
    if (index < 0 || index >= 11) return;
    QMutexLocker lock(&m_statusLock);
    if (index < 9) {
        uint8_t msg[14] = {0x8f, 0x24, 0, 10, 0x29, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        for (int i = 0; i < 9; ++i) msg[5 + i] = m_car.mfaFlags[i];
        msg[5 + index] = value;
        lock.unlock();
        SendVmfMsg(msg, sizeof(msg));
    } else if (index == 10) {
        // 0x000b3968 OnSetBAPConvenConsume: {0x2c, eco(+0x269), conv}
        const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0x2c, m_car.mfaFlags[9], value};
        lock.unlock();
        SendVmfMsg(msg, sizeof(msg));
    } else {
        // 0x000b3a10 OnSetBAPEcoTips: {0x2d, eco, conv(+0x268)}
        const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0x2d, value, m_car.mfaFlags[10]};
        lock.unlock();
        SendVmfMsg(msg, sizeof(msg));
    }
}

// 0x000b92b8 VBAPProxy::RequestStartStopStopReasons
void VBAPProxy::RequestStartStopStopReasons() {
    const uint8_t msg[10] = {0x8f, 0x24, 0, 6, 0xac, 5, 0, 1, 0, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b9314 VBAPProxy::RequestStartStopRestartReasons
void VBAPProxy::RequestStartStopRestartReasons() {
    const uint8_t msg[10] = {0x8f, 0x24, 0, 6, 0xad, 5, 0, 1, 0, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b9370 VBAPProxy::RequestStartStopProhibitReasons
void VBAPProxy::RequestStartStopProhibitReasons() {
    const uint8_t msg[10] = {0x8f, 0x24, 0, 6, 0xae, 5, 0, 1, 0, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b93cc VBAPProxy::RequestStartStopStopReasonItems
void VBAPProxy::RequestStartStopStopReasonItems(uint16_t start, uint16_t count) {
    const uint8_t msg[10] = {0x8f, 0x24, 0, 6, 0xac, 1,
                             static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start),
                             static_cast<uint8_t>(count >> 8), static_cast<uint8_t>(count)};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b9438 VBAPProxy::RequestStartStopRestartReasonItems
void VBAPProxy::RequestStartStopRestartReasonItems(uint16_t start, uint16_t count) {
    const uint8_t msg[10] = {0x8f, 0x24, 0, 6, 0xad, 1,
                             static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start),
                             static_cast<uint8_t>(count >> 8), static_cast<uint8_t>(count)};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b94a4 VBAPProxy::RequestStartStopProhibitReasonItems
// STOCK-QUIRK: 0x000b94a4 transmits selector 0xad instead of 0xae.
void VBAPProxy::RequestStartStopProhibitReasonItems(uint16_t start, uint16_t count) {
    const uint8_t msg[10] = {0x8f, 0x24, 0, 6, 0xad, 1,
                             static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start),
                             static_cast<uint8_t>(count >> 8), static_cast<uint8_t>(count)};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2074 VBAPProxy::OnsetBapEscStatus
void VBAPProxy::OnsetBapEscStatus(uint8_t status) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x0f, status};
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnsetBapEscStatus");
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b34ec VBAPProxy::OnSetBAPTiresConfirm
void VBAPProxy::OnSetBAPTiresConfirm() {
    const uint8_t msg[5] = {0x8f, 0x24, 0, 1, 0x39};
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSetBAPTiresConfirm");
    SendVmfMsg(msg, sizeof(msg));
}

// 0x002875d4 VBAPProxy::OnSetBAPMirror
// DEVIATION: shares the 3-byte 0x1a mirror command across sync/lower/fold (0x2875d4, 0x287598, 0x28755c).
void VBAPProxy::OnSetBAPMirror(int which, uint8_t value) {
    QMutexLocker lock(&m_statusLock);
    uint8_t sync = m_car.mirrorSync;
    uint8_t lower = m_car.mirrorLower;
    uint8_t fold = m_car.mirrorFold;
    lock.unlock();
    if (which == 0) sync = value;
    else if (which == 1) lower = value;
    else if (which == 2) fold = value;
    const uint8_t msg[8] = {0x8f, 0x24, 0, 4, 0x1a, sync, lower, fold};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x002876c4 VBAPProxy::OnSetBAPAutoWiper
void VBAPProxy::OnSetBAPAutoWiper(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x1b, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00287688 VBAPProxy::OnSetBAPAutoWiperReverse
void VBAPProxy::OnSetBAPAutoWiperReverse(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x1c, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2fc4 VBAPProxy::OnSetBAPSeatKeyActive
void VBAPProxy::OnSetBAPSeatKeyActive(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0xa3, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b3014 VBAPProxy::OnSetBAPSeatEasyEntry
void VBAPProxy::OnSetBAPSeatEasyEntry(uint8_t left, uint8_t right) {
    const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0x90, left, right};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0027b29c VBAPProxy::OnSetBAPWdwAutoClose
void VBAPProxy::OnSetBAPWdwAutoClose(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x18, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0027b2d0 VBAPProxy::OnSetBAPOpenComfort
void VBAPProxy::OnSetBAPOpenComfort(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x7f, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2bb0 VBAPProxy::OnSetBAPAutoRainClose
void VBAPProxy::OnSetBAPAutoRainClose(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x80, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2d40 VBAPProxy::OnSetBAPDoorOpen
void VBAPProxy::OnSetBAPDoorOpen(uint8_t zone, uint8_t mode) {
    const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0x13, zone, mode};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2de4 VBAPProxy::OnSetBAPAutoLock
void VBAPProxy::OnSetBAPAutoLock(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x14, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2e84 VBAPProxy::OnSetBAPAutoUnlock
void VBAPProxy::OnSetBAPAutoUnlock(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x15, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2f24 VBAPProxy::OnSetBAPEasyOpen
void VBAPProxy::OnSetBAPEasyOpen(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x7e, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2cf0 VBAPProxy::OnSetBAPBootCover
void VBAPProxy::OnSetBAPBootCover(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0xb3, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b3068 VBAPProxy::OnSetBAPAlarmSystem
void VBAPProxy::OnSetBAPAlarmSystem(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x16, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b3108 VBAPProxy::OnSetBAPIntMonitorSystem
void VBAPProxy::OnSetBAPIntMonitorSystem(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x17, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b5164 VBAPProxy::OnSetBAPResetCategory
// DEVIATION: shares the 1-byte reset command across 0x41..0x46 and 0xa4..0xa7 (0xb5164..0xb6024).
void VBAPProxy::OnSetBAPResetCategory(uint8_t selector) {
    const uint8_t msg[5] = {0x8f, 0x24, 0, 1, selector};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b178c VBAPProxy::OnReqCarVsPersonalizationLength
void VBAPProxy::OnReqCarVsPersonalizationLength() {
    const uint8_t msg[13] = {0x8f, 0x24, 0, 9, 0xa0, 5, 0, 1, 0, 0x0a, 0, 0, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b1884 VBAPProxy::OnReqCarVsPersonalizationData
void VBAPProxy::OnReqCarVsPersonalizationData(uint8_t start, uint8_t count) {
    const uint8_t msg[13] = {0x8f, 0x24, 0, 9, 0xa0, 1, 0, start, 0, count, 0, 0, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b1994 VBAPProxy::OnSetCarVsPersonalizationData
void VBAPProxy::OnSetCarVsPersonalizationData(uint8_t index, const char* name, uint8_t len) {
    if (!name || index >= 4) return;
    uint8_t n = len > 48 ? 48 : len;
    uint8_t msg[60] = {0};
    msg[0] = 0x8f;
    msg[1] = 0x24;
    msg[2] = 0;
    msg[3] = static_cast<uint8_t>(n + 8);
    msg[4] = 0xa0;
    msg[5] = 2;
    msg[6] = 0;
    msg[7] = index;
    msg[8] = 0;
    msg[9] = 1;
    {
        QMutexLocker lock(&m_statusLock);
        msg[10] = m_car.persUsers[index].type;
    }
    msg[11] = n;
    memcpy(msg + 12, name, n);
    SendVmfMsg(msg, static_cast<uint16_t>(n + 12));
}

// 0x000b48f8 VBAPProxy::OnSetBAPPersonalStatus
void VBAPProxy::OnSetBAPPersonalStatus(uint8_t active, uint8_t keyAssign) {
    const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0xb5, active, keyAssign};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b60c0 VBAPProxy::OnSetBAPUserProfileAction
void VBAPProxy::OnSetBAPUserProfileAction(uint8_t op, uint8_t action, uint8_t user) {
    const uint8_t msg[8] = {0x8f, 0x24, 0, 4, 0xb6, op, action, user};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b0b60 VBAPProxy::OnSetBAPScalarSetting
// DEVIATION: shares the 2-byte {0x8f,0x24,0,2,sel,val} sender across Light (0x0b..0x0e,0x7b,0x95..0x9f)
// and Driver Assistance (0x82..0x8f,0x92,0x94,0xa1,0xa2) setters (0xb0a44..0xb1e48).
void VBAPProxy::OnSetBAPScalarSetting(uint8_t selector, uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, selector, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b9510 VBAPProxy::OnSetBAPReadFPALength
void VBAPProxy::OnSetBAPReadFPALength() {
    const uint8_t msg[18] = {0x8f, 0x24, 0, 0x0e, 0x81, 5, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b95c4 VBAPProxy::OnSetBAPReadFPAConfig
void VBAPProxy::OnSetBAPReadFPAConfig(uint16_t start, uint16_t count) {
    const uint8_t msg[18] = {0x8f, 0x24, 0, 0x0e, 0x81, 1,
                             static_cast<uint8_t>(start >> 8), static_cast<uint8_t>(start),
                             static_cast<uint8_t>(count >> 8), static_cast<uint8_t>(count),
                             0, 7, 0, 0, 0, 0, 0, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b9690 VBAPProxy::OnSetBAPChangeFPAConfig
void VBAPProxy::OnSetBAPChangeFPAConfig(uint8_t index, uint8_t value) {
    uint32_t mask = 0;
    {
        QMutexLocker lock(&m_statusLock);
        if (index < 32) mask = m_car.fpaItems[index].validMask;
    }
    const uint8_t msg[18] = {0x8f, 0x24, 0, 0x0e, 0x81, 2, 0, index, 0, 1, 0, 7,
                             static_cast<uint8_t>(mask >> 24), static_cast<uint8_t>(mask >> 16),
                             static_cast<uint8_t>(mask >> 8), static_cast<uint8_t>(mask), value, 0};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b6160 VBAPProxy::OnSetBAPResetIndividualProfile
void VBAPProxy::OnSetBAPResetIndividualProfile() {
    const uint8_t msg[5] = {0x8f, 0x24, 0, 1, 0xb7};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4ecc VBAPProxy::OnSetBAPClimateCMD
void VBAPProxy::OnSetBAPClimateCMD(uint32_t word, uint8_t b4) {
    const uint8_t b0 = static_cast<uint8_t>(word & 0xff);
    const uint8_t b1 = static_cast<uint8_t>((word >> 8) & 0xff);
    const uint8_t b2 = static_cast<uint8_t>((word >> 16) & 0xff);
    const uint8_t b3 = static_cast<uint8_t>((word >> 24) & 0xff);
    const uint8_t msg[10] = {0x8f, 0x24, 0, 6, 0x4a, b0, b1, b2, b3, b4};
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSetBAPClimateCMD");
    SendVmfMsg(msg, sizeof(msg));
    QMutexLocker lock(&m_statusLock);
    m_car.climLastCmd[0] = b0;
    m_car.climLastCmd[1] = b1;
    m_car.climLastCmd[2] = b2;
    m_car.climLastCmd[3] = b3;
    m_car.climLastCmd[4] = b4;
}

// 0x000b9034 VBAPProxy::OnSetBAPClimateOFF
void VBAPProxy::OnSetBAPClimateOFF(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0xaf, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4098 VBAPProxy::OnSetBAPClimateSWHeater
void VBAPProxy::OnSetBAPClimateSWHeater(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x21, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4cd8 VBAPProxy::OnSetBAPClimateSteeringWheelHeater
void VBAPProxy::OnSetBAPClimateSteeringWheelHeater(uint8_t value) {
    uint8_t b1, b2, b3;
    {
        QMutexLocker lock(&m_statusLock);
        b1 = m_car.climSwHeater[1];
        b2 = m_car.climSwHeater[2];
        b3 = m_car.climSwHeater[3];
    }
    const uint8_t msg[9] = {0x8f, 0x24, 0, 5, 0x38, value, b1, b2, b3};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00292034 VBAPProxy::OnSetBAPClimateSeatWheelHeater
void VBAPProxy::OnSetBAPClimateSeatWheelHeater(uint8_t syncSeat) {
    uint8_t b0, b1, b2;
    {
        QMutexLocker lock(&m_statusLock);
        b0 = m_car.climSwHeater[0];
        b1 = m_car.climSwHeater[1];
        b2 = m_car.climSwHeater[2];
    }
    const uint8_t msg[9] = {0x8f, 0x24, 0, 5, 0x21, b0, b1, b2, syncSeat};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b45ec VBAPProxy::OnSetBAPSteelWheelHeaterOnOff
void VBAPProxy::OnSetBAPSteelWheelHeaterOnOff() {
    uint8_t active, autoOn, level, sync;
    {
        QMutexLocker lock(&m_statusLock);
        m_car.heaterSteer ^= 1;
        active = m_car.heaterSteer;
        autoOn = m_car.climSwHeaterAuto;
        level = m_car.climSwHeaterLevel;
        sync = m_car.climSwHeaterSync;
    }
    const uint8_t msg[9] = {0x8f, 0x24, 0, 5, 0x38, active, autoOn, level, sync};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4764 VBAPProxy::OnSetBAPSteelWheelHeaterSet
void VBAPProxy::OnSetBAPSteelWheelHeaterSet(uint8_t value) {
    uint8_t autoOn, level, sync;
    {
        QMutexLocker lock(&m_statusLock);
        autoOn = m_car.climSwHeaterAuto;
        level = m_car.climSwHeaterLevel;
        sync = m_car.climSwHeaterSync;
    }
    const uint8_t msg[9] = {0x8f, 0x24, 0, 5, 0x38, value, autoOn, level, sync};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x002a2c30 VBAPProxy::OnSetBAPSteelWheelHeaterAutoOnOff
// Stock inlines this helper at 0x000b46a8 (called from VCarClimate::OnBtnAutoClicked 0x002a2c30).
void VBAPProxy::OnSetBAPSteelWheelHeaterAutoOnOff(uint8_t value) {
    uint8_t active, level, sync;
    {
        QMutexLocker lock(&m_statusLock);
        active = m_car.heaterSteer;
        level = m_car.climSwHeaterLevel;
        sync = m_car.climSwHeaterSync;
    }
    const uint8_t msg[9] = {0x8f, 0x24, 0, 5, 0x38, active, value, level, sync};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4818 VBAPProxy::OnSetBAPWindowHeaterOnOff
void VBAPProxy::OnSetBAPWindowHeaterOnOff(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x37, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4540 VBAPProxy::OnSetBAPWindowHeaterToggle
void VBAPProxy::OnSetBAPWindowHeaterToggle() {
    uint8_t next;
    {
        QMutexLocker lock(&m_statusLock);
        m_car.heaterWindow ^= 1;
        next = m_car.heaterWindow;
    }
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x37, next};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00292104 VBAPProxy::OnSetBAPClimateAutoWinHeater
void VBAPProxy::OnSetBAPClimateAutoWinHeater(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x20, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x002921dc VBAPProxy::OnSetBAPClimateAutoAuxiliaryHeater
void VBAPProxy::OnSetBAPClimateAutoAuxiliaryHeater(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x1f, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00292248 VBAPProxy::OnSetBAPClimateAutoAirCirculation
void VBAPProxy::OnSetBAPClimateAutoAirCirculation(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x1e, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00276e90 VBAPProxy::OnSetBAPClimateACSetup
void VBAPProxy::OnSetBAPClimateACSetup(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x1d, value};
    SendVmfMsg(msg, sizeof(msg));
    QMutexLocker lock(&m_statusLock);
    m_car.climProfile = value;
}

// 0x00277044 VBAPProxy::OnSetBAPClimateSYNC
void VBAPProxy::OnSetBAPClimateSYNC(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0xa8, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00276fd8 VBAPProxy::OnSetBAPClimateRearLock
void VBAPProxy::OnSetBAPClimateRearLock(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0xb0, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00272788 VBAPProxy::OnSetBAPClimateRearTemperature
void VBAPProxy::OnSetBAPClimateRearTemperature(uint16_t tempTenths, uint8_t unit) {
    const uint8_t msg[8] = {0x8f, 0x24, 0, 4, 0xa9,
                            static_cast<uint8_t>(tempTenths >> 8),
                            static_cast<uint8_t>(tempTenths & 0xff), unit};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4498 VBAPProxy::OnSetBAPAirClean
void VBAPProxy::OnSetBAPAirClean(uint8_t value) {
    uint8_t active;
    {
        QMutexLocker lock(&m_statusLock);
        active = m_car.climPureAirActive;
    }
    const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0x7d, active, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4e2c VBAPProxy::OnSetBAPClimateParkheaterMode
void VBAPProxy::OnSetBAPClimateParkheaterMode(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x23, value};
    SendVmfMsg(msg, sizeof(msg));
}

// Stock 0x000b4d8c VBAPProxy::OnSetBAPClimateParkheaterStatus (merged into 0x2a82bc)
void VBAPProxy::OnSetBAPClimateParkheaterStatus(uint8_t value) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x22, value};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4fd0 VBAPProxy::OnSetBAPClimateTimerDuration
void VBAPProxy::OnSetBAPClimateTimerDuration(uint8_t value) {
    uint8_t step;
    {
        QMutexLocker lock(&m_statusLock);
        step = m_car.climParkDurStep;
        m_car.climParkDuration = value;
    }
    const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0x25, value, step};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b5080 VBAPProxy::OnSetBAPClimateSeatHeaterLevel
void VBAPProxy::OnSetBAPClimateSeatHeaterLevel(uint8_t seatIdx1to4, uint8_t level) {
    uint8_t sel = 0x4c;
    if (seatIdx1to4 == 2) sel = 0x4e;
    else if (seatIdx1to4 == 3) sel = 0x4d;
    else if (seatIdx1to4 == 4) sel = 0x4f;
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, sel, level};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b7dfc VBAPProxy::OnSetBAPClimateTimerAdjust
void VBAPProxy::OnSetBAPClimateTimerAdjust(uint8_t timerIdx1to3, uint8_t minute, uint8_t hour, uint8_t weekday) {
    const uint8_t idx = (timerIdx1to3 >= 1 && timerIdx1to3 <= 3) ? timerIdx1to3 : 1;
    const uint8_t sel = static_cast<uint8_t>(0x25 + idx);
    if (weekday == 8) {
        {
            QMutexLocker lock(&m_statusLock);
            CarStatus::ClimTimer& t = m_car.climTimers[idx - 1];
            t.minute = minute;
            t.hour = hour;
            t.weekday = 8;
        }
        const uint8_t msg[8] = {0x8f, 0x24, 0, 4, sel, 3, minute, hour};
        SendVmfMsg(msg, sizeof(msg));
    } else if (weekday >= 1 && weekday <= 7) {
        const time_t nowT = time(0);
        struct tm nowTm;
        memset(&nowTm, 0, sizeof(nowTm));
        localtime_r(&nowT, &nowTm);
        CarStatus::ClimTimer t = {};
        ComputeClimateTimerNextDate(minute, hour, weekday,
                                    nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday,
                                    nowTm.tm_hour, nowTm.tm_min, &t);
        {
            QMutexLocker lock(&m_statusLock);
            m_car.climTimers[idx - 1] = t;
        }
        const uint8_t msg[12] = {0x8f, 0x24, 0, 8, sel, 0, minute, hour,
                                 t.day, t.month, t.yearHi, t.yearLo};
        SendVmfMsg(msg, sizeof(msg));
    } else {
        const uint8_t msg[8] = {0x8f, 0x24, 0, 4, sel, 0, 0, 0};
        SendVmfMsg(msg, sizeof(msg));
    }
}

// 0x000b8008 VBAPProxy::OnSetBAPClimateParkheaterTimerSelect
void VBAPProxy::OnSetBAPClimateParkheaterTimerSelect(uint8_t sel) {
    CarStatus::ClimTimer timers[3];
    {
        QMutexLocker lock(&m_statusLock);
        for (int i = 0; i < 3; ++i) timers[i] = m_car.climTimers[i];
    }
    for (int i = 0; i < 3; ++i) {
        OnSetBAPClimateTimerAdjust(static_cast<uint8_t>(i + 1),
                                   timers[i].minute, timers[i].hour, timers[i].weekday);
    }
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x24, sel};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b5db4 VBAPProxy::OnSetBAPResetClimateSetting
void VBAPProxy::OnSetBAPResetClimateSetting() {
    const uint8_t msg[5] = {0x8f, 0x24, 0, 1, 0x46};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b62d8 VBAPProxy::OnSetBAPFpaPopUp
void VBAPProxy::OnSetBAPFpaPopUp(uint8_t op, uint8_t id) {
    const uint8_t msg[7] = {0x8f, 0x24, 0, 3, 0x4b, op, id};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0029b5e8 VBAPProxy::OnsetBapSelectProfile
// Stock inlines this {0x8f,0x24,0,2,0x47,profile} sender across VCarFpaPage's 7 profile slots.
void VBAPProxy::OnsetBapSelectProfile(uint8_t profile) {
    const uint8_t msg[6] = {0x8f, 0x24, 0, 2, 0x47, profile};
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnsetBapEscStatus");
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000afcc0 VBAPProxy::IsFpaAvailable
bool VBAPProxy::IsFpaAvailable() const {
    const CarStatus car = GetCarStatus();
    const CarAdaptation adapt = VDiagProxy::Instance()->GetAdaptation();
    const bool ign = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    return ::IsFpaAvailable(car, adapt, ign);
}

// 0x000b6714 VBAPProxy::CloseFpaPopup
void VBAPProxy::CloseFpaPopup() {
    bool shown = false;
    uint32_t id = 0;
    {
        QMutexLocker lock(&m_statusLock);
        shown = m_car.fpaPopupShown;
        id = m_car.fpaPopupId;
    }
    if (shown) {
        OnSetBAPFpaPopUp(4, static_cast<uint8_t>(id));
    }
    if (VDisplayProxy::Instance()->GetPopPageState(0xb1) == VDisplayProxy::kPopShown) {
        VDisplayProxy::Instance()->ClosePage(0xb1);
    }
}

// 0x000b98dc VBAPProxy::OnSendNetworkSafecodeLockState
void VBAPProxy::OnSendNetworkSafecodeLockState(uint8_t state) {
    const uint8_t msg[6] = {0x8f, 0x30, 0, 2, 2, state};
    SendVmfMsg(msg, sizeof(msg));
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSendNetworkSafecodeLockState pData[5]=%d", state);
}

// 0x000b6db8 VBAPProxy::UpdateClimateFunctions
void VBAPProxy::UpdateClimateFunctions() {
    const CarAdaptation adapt = VDiagProxy::Instance()->GetAdaptation();
    const bool ign = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    QMutexLocker lock(&m_statusLock);
    UpdateClimateFunctionList(&m_car, adapt, ign);
}

// 0x000b7710 VBAPProxy::ComputeDisplayMode
uint32_t VBAPProxy::ComputeDisplayMode() {
    VPowerProxy* power = VPowerProxy::Instance();
    uint8_t f0 = 0, f1 = 0, f2 = 0;
    power->GetTimeDisplayFlags(&f0, &f1, &f2);
    const bool standbyClock = VPSSProxy::Instance()->GetSetupField(kSetupClock) != 0 && f1 == 1;
    const uint32_t mode = ComputeClimateDisplayMode(
        power->GetPowerState(),
        VBTProxy::Instance()->GetCallNum(),
        static_cast<uint8_t>(VAudioProxy::Instance()->GetAudioMode()),
        standbyClock,
        VDisplayProxy::Instance()->ScreenOffEnabled());
    QMutexLocker lock(&m_statusLock);
    m_car.climDisplayMode = mode;
    return mode;
}

// 0x000b783c VBAPProxy::UpdateClimateDisplayMode
void VBAPProxy::UpdateClimateDisplayMode() {
    {
        QMutexLocker lock(&m_statusLock);
        if (m_car.climPopupShown) return;
        m_car.climPopupShown = true;
    }
    const uint32_t mode = ComputeDisplayMode();
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (display->GetPopPageState(0xb0) == VDisplayProxy::kPopShown) {
        display->ForceClosePage(0xb0);
    }
    // ForceShowScreen(0x1f) clears climPopupShown and replies 0x0f0f0604 if SafeCode blocks it.
    display->ForceShowScreen(0x1f);
    if (!IsClimatePopupShown()) return;
    if (display->GetPopPageState(0xa9) == VDisplayProxy::kPopShown) {
        display->ClosePage(0xa9);
    }
    if (display->GetPopPageState(0xb1) == VDisplayProxy::kPopShown) {
        display->ClosePage(0xb1);
    }
    bool fpaShown = false;
    {
        QMutexLocker lock(&m_statusLock);
        fpaShown = m_car.fpaPopupShown;
    }
    if (fpaShown) CloseFpaPopup();
    if (mode == 2) {
        display->UpdateBacklight();
        display->ScheduleBacklight(300);
    } else if (mode == 4) {
        VPowerProxy::Instance()->RestoreBacklight();
        display->ScheduleBacklight(300);
    }
}

// 0x000b794c VBAPProxy::UpdateSeatheaterDisplayMode
void VBAPProxy::UpdateSeatheaterDisplayMode() {
    const uint32_t mode = ComputeDisplayMode();
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ShowPopPage(0x8d);
    if (mode == 2) {
        display->UpdateBacklight();
        display->ScheduleBacklight(300);
    } else if (mode == 4 && !IsClimatePopupShown()) {
        VPowerProxy::Instance()->TurnOnBacklightDirect();
        display->ScheduleBacklight(300);
    }
}

// 0x000afbe4 VBAPProxy::IsOpsAvailable
bool VBAPProxy::IsOpsAvailable() const {
    const CarStatus car = GetCarStatus();
    const CarAdaptation adapt = VDiagProxy::Instance()->GetAdaptation();
    const uint8_t plat = VPowerProxy::Instance()->GetPlatformType();
    const bool ign = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    return ::IsOpsAvailable(plat, car, adapt, ign);
}

// 0x000b1ec0 VBAPProxy::GetOpsSensorLayout
int VBAPProxy::GetOpsSensorLayout() const {
    return ::GetOpsSensorLayout(GetCarStatus());
}

// 0x000b6ca0 VBAPProxy::SetOpsPopupMode
void VBAPProxy::SetOpsPopupMode(uint8_t mode) {
    uint8_t oldMode = 0;
    {
        QMutexLocker lock(&m_statusLock);
        oldMode = m_car.opsPopupMode;
        m_car.opsPopupMode = mode;
    }
    if (oldMode != mode) {
        NotifyOpsModeTransition(oldMode, mode);
    }
}

// DEVIATION: stock VCameraProxy thread (0x0004d324) polls opsPopupMode every
// 200 ms and invokes VControlTask::CameraSubsystemNotifyMsg(1/0) on edges.
// Driving the exact same transition directly removes polling latency.
void VBAPProxy::NotifyOpsModeTransition(uint8_t oldMode, uint8_t newMode) {
    VControlTask* ctrl = VControlTask::Instance();
    if (!ctrl) return;
    if (newMode >= 1 && newMode <= 5) {
        ctrl->CameraSubsystemNotifyMsg(1);
    } else if (newMode == 0 && oldMode != 0) {
        ctrl->CameraSubsystemNotifyMsg(0);
        VDisplayProxy::Instance()->UpdateBacklight();
    }
}

// 0x000b6b70 VBAPProxy::OnSetBAPOPSPopUp
void VBAPProxy::OnSetBAPOPSPopUp(uint8_t cmd, uint8_t val) {
    const uint8_t msg[7] = {0x8f, 0x24, 0x00, 0x03, 0x49, cmd, val};
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSetBAPOPSPopUp %d %d", cmd, val);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b6c7c VBAPProxy::CloseOpsPopup
void VBAPProxy::CloseOpsPopup() {
    OnSetBAPOPSPopUp(4, GetOpsPopupMode());
}

// 0x000b6c94 VBAPProxy::OpenOpsPopup
void VBAPProxy::OpenOpsPopup() {
    OnSetBAPOPSPopUp(3, 1);
}

// 0x000b0218 VBAPProxy::onSetApsMuteCmd
void VBAPProxy::onSetApsMuteCmd(uint8_t val) {
    const uint8_t msg[6] = {0x8f, 0x24, 0x00, 0x02, 0x01, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b0358 VBAPProxy::onSetApsSetupManeuverCmd
void VBAPProxy::onSetApsSetupManeuverCmd(uint8_t val) {
    const uint8_t msg[6] = {0x8f, 0x24, 0x00, 0x02, 0xb1, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0014b818 VBAPProxy::onSetApsManeuverCmd
void VBAPProxy::onSetApsManeuverCmd(uint8_t val) {
    const uint8_t msg[6] = {0x8f, 0x24, 0x00, 0x02, 0xb2, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b2f74 VBAPProxy::OnSetBAPPdcAutoActivate
void VBAPProxy::OnSetBAPPdcAutoActivate(uint8_t val) {
    const uint8_t msg[6] = {0x8f, 0x24, 0x00, 0x02, 0xaa, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4138 VBAPProxy::OnSetBAPPdcActive
void VBAPProxy::OnSetBAPPdcActive(uint8_t val) {
    const uint8_t msg[6] = {0x8f, 0x24, 0x00, 0x02, 0x10, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b41d8 VBAPProxy::OnSetBAPPdcFrontVolume
void VBAPProxy::OnSetBAPPdcFrontVolume(uint8_t vol) {
    uint8_t freq = 1;
    {
        QMutexLocker lock(&m_statusLock);
        freq = m_car.pdcFrontFreq;
        m_pdcPending[0] = 1;
    }
    const uint8_t msg[7] = {0x8f, 0x24, 0x00, 0x03, 0x11, freq, vol};
    SendVmfMsg(msg, sizeof(msg));
}

// Stock 0x000b4288 (inlined in 0x3760a8): VBAPProxy::OnSetBAPPdcFrontFreq.
void VBAPProxy::OnSetBAPPdcFrontFreq(uint8_t freq) {
    uint8_t vol = 1;
    {
        QMutexLocker lock(&m_statusLock);
        vol = m_car.pdcFrontVol;
        m_pdcPending[1] = 1;
    }
    const uint8_t msg[7] = {0x8f, 0x24, 0x00, 0x03, 0x11, freq, vol};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b4338 VBAPProxy::OnSetBAPPdcRearVolume
void VBAPProxy::OnSetBAPPdcRearVolume(uint8_t vol) {
    uint8_t freq = 1;
    {
        QMutexLocker lock(&m_statusLock);
        freq = m_car.pdcRearFreq;
        m_pdcPending[2] = 1;
    }
    const uint8_t msg[7] = {0x8f, 0x24, 0x00, 0x03, 0x12, freq, vol};
    SendVmfMsg(msg, sizeof(msg));
}

// Stock 0x000b43e8 (inlined in 0x3760a8): VBAPProxy::OnSetBAPPdcRearFreq.
void VBAPProxy::OnSetBAPPdcRearFreq(uint8_t freq) {
    uint8_t vol = 1;
    {
        QMutexLocker lock(&m_statusLock);
        vol = m_car.pdcRearVol;
        m_pdcPending[3] = 1;
    }
    const uint8_t msg[7] = {0x8f, 0x24, 0x00, 0x03, 0x12, freq, vol};
    SendVmfMsg(msg, sizeof(msg));
}

// Part of 0x000b9970 (cases 0x4b / 0x59): OPS/RVC popup handshake.
void VBAPProxy::HandleOpsPopupCmd(const uint8_t* data, uint16_t len) {
    if (len < 3) return;
    const uint8_t op = data[1];
    const uint8_t mode = data[2];
    if (op == 1) {
        // Request
        if (mode == 0) {
            OnSetBAPOPSPopUp(4, 0);
        } else {
            OnSetBAPOPSPopUp(3, mode);
        }
        return;
    }
    if (op == 0) {
        // Update
        if (mode == 1 || mode == 2) {
            OnSetBAPOPSPopUp(IsOpsAvailable() ? 3 : 4, mode);
        } else if (mode != 0) {
            OnSetBAPOPSPopUp(3, mode);
        } else {
            OnSetBAPOPSPopUp(4, 0);
        }
        if (mode != 0) CloseFpaPopup();
        return;
    }
    if (op == 2) {
        // Acknowledge
        uint8_t oldMode = 0;
        uint8_t newMode = 0;
        bool reject = false;
        {
            QMutexLocker lock(&m_statusLock);
            oldMode = m_car.opsPopupMode;
            newMode = oldMode;
            m_car.opsPopupActive = (mode != 0);
        }
        if (mode == 0) {
            newMode = 0;
        } else if (mode == 1 || mode == 2) {
            if (!IsOpsAvailable()) {
                reject = true;
            } else {
                newMode = mode;
            }
        } else if (mode == 3) {
            {
                QMutexLocker lock(&m_statusLock);
                m_car.opsRvcFlag = (len >= 4 && data[3] != 0);
            }
            newMode = 3;
        } else if (mode == 4 || mode == 5) {
            newMode = mode;
        }
        if (reject) {
            OnSetBAPOPSPopUp(4, mode);
            return;
        }
        {
            QMutexLocker lock(&m_statusLock);
            m_car.opsPopupMode = newMode;
        }
        if (mode != 0) CloseFpaPopup();
        if (newMode != oldMode || (newMode == 5)) {
            NotifyOpsModeTransition(oldMode, newMode);
        }
    }
}

static uint32_t PackClimCmdWord(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3) {
    return static_cast<uint32_t>(b0) |
           (static_cast<uint32_t>(b1) << 8) |
           (static_cast<uint32_t>(b2) << 16) |
           (static_cast<uint32_t>(b3) << 24);
}

// Part of 0x000b9970 (case 0x4c): climate display-mode request / ack handshake.
void VBAPProxy::HandleClimateDisplayMode(const uint8_t* data, uint16_t len) {
    if (len < 6) return;
    if (data[1] == 1) {
        const CarAdaptation adapt = VDiagProxy::Instance()->GetAdaptation();
        const uint8_t a8 = adapt.flags[8];
        const bool ign = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
        CarStatus car = GetCarStatus();
        if ((a8 & 1) == 0 || (!ign && ((a8 >> 1) & 1) == 0)) {
            OnSetBAPClimateCMD(PackClimCmdWord(4, data[2], data[3], data[4]), data[5]);
            return;
        }
        if (car.vehicleSpeed != 0 && ((a8 >> 3) & 1) != 0) {
            OnSetBAPClimateCMD(PackClimCmdWord(4, data[2], data[3], data[4]), data[5]);
            VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
            return;
        }
        if (car.speedDrivingLock && ((a8 >> 2) & 1) == 0) {
            OnSetBAPClimateCMD(PackClimCmdWord(4, data[2], data[3], data[4]), data[5]);
            VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
            return;
        }
        bool anyClimAvail = false;
        for (unsigned id = 0x30; id <= 0x3f; ++id) {
            if (car.fsg[id].status == 2) { anyClimAvail = true; break; }
        }
        if (!anyClimAvail) {
            OnSetBAPClimateCMD(PackClimCmdWord(4, data[2], data[3], data[4]), data[5]);
            return;
        }
        if (data[2] == 6) {
            OnSetBAPClimateCMD(PackClimCmdWord(3, 6, data[3], data[4]), data[5]);
            return;
        }
        if (data[2] == 0x0f && data[3] == 0x0f && data[4] == 0x0f && data[5] == 0x0f) {
            OnSetBAPClimateCMD(0x0f0f0f04u, 0x0f);
            return;
        }
        const bool reqFL = data[2] == 2;
        const bool reqFR = data[3] == 2;
        const bool reqRL = data[4] == 3;
        const bool reqRR = data[5] == 3;
        if (reqFL || reqFR || reqRL || reqRR) {
            bool ok = true;
            if (reqFL && !car.climSeatFunc[0]) ok = false;
            if (reqRL && (!car.climSeatFunc[0] || !car.climSeatFunc[1])) ok = false;
            if (reqFR && !car.climSeatFunc[2]) ok = false;
            if (reqRR && !car.climSeatFunc[2]) ok = false;
            if (ok) {
                bool alreadyShown = true;
                if (reqFL && !car.climSeatPopup[0]) alreadyShown = false;
                if (reqRL && !car.climSeatPopup[1]) alreadyShown = false;
                if (reqFR && !car.climSeatPopup[2]) alreadyShown = false;
                if (reqRR && !car.climSeatPopup[3]) alreadyShown = false;
                const uint8_t op = alreadyShown ? 4 : 3;
                OnSetBAPClimateCMD(PackClimCmdWord(op,
                                                   reqFL ? 2 : 0x0f,
                                                   reqFR ? 2 : 0x0f,
                                                   reqRL ? 3 : 0x0f),
                                   reqRR ? 3 : 0x0f);
            }
        }
        return;
    }
    if (data[1] == 2) {
        CarStatus car = GetCarStatus();
        if (car.climLastCmd[0] != 3) return;
        const uint8_t b1 = car.climLastCmd[1];
        const uint8_t b2 = car.climLastCmd[2];
        const uint8_t b3 = car.climLastCmd[3];
        const uint8_t b4 = car.climLastCmd[4];
        if (b1 == 6) {
            UpdateClimateDisplayMode();
            return;
        }
        const bool leftReq = (b1 == 2 || b3 == 3);
        const bool rightReq = (b2 == 2 || b4 == 3);
        if (leftReq && !rightReq && b2 == 0x0f && b4 == 0x0f) {
            if (car.climSeatFunc[0]) {
                if (car.climSeatFunc[1]) {
                    SetSeatPopupFlag(0, 1);
                    SetSeatPopupFlag(1, 1);
                    UpdateSeatheaterDisplayMode();
                } else if (car.climFuncSwHeater != 0) {
                    SetSeatPopupFlag(0, 1);
                    UpdateSeatheaterDisplayMode();
                }
            }
        } else if (!leftReq && rightReq && b1 == 0x0f && b3 == 0x0f) {
            if (car.climSeatFunc[2]) {
                if (car.climSeatFunc[3]) {
                    SetSeatPopupFlag(2, 1);
                    SetSeatPopupFlag(3, 1);
                    UpdateSeatheaterDisplayMode();
                } else if (car.climFuncSwHeater != 0) {
                    SetSeatPopupFlag(2, 1);
                    UpdateSeatheaterDisplayMode();
                }
            }
        } else if (leftReq && rightReq) {
            bool anySet = false;
            if (!car.climSeatFunc[0]) {
                if (car.climSeatFunc[2] && !car.climSeatFunc[1] && !car.climSeatFunc[3]) {
                    if (car.climFuncSwHeater == 0) {
                        OnSetBAPClimateCMD(0x0f0f0f04u, 0x0f);
                        return;
                    }
                    SetSeatPopupFlag(2, 1);
                    anySet = true;
                }
            } else if (!car.climSeatFunc[2]) {
                if (!car.climSeatFunc[1] && !car.climSeatFunc[3]) {
                    if (car.climFuncSwHeater == 0) {
                        OnSetBAPClimateCMD(0x0f0f0f04u, 0x0f);
                        return;
                    }
                    SetSeatPopupFlag(0, 1);
                    anySet = true;
                }
            } else if (!car.climSeatFunc[1]) {
                if (!car.climSeatFunc[3]) {
                    if (car.climFuncSwHeater == 0) {
                        OnSetBAPClimateCMD(0x0f0f0f04u, 0x0f);
                        return;
                    }
                    SetSeatPopupFlag(0, 1);
                    SetSeatPopupFlag(2, 1);
                    anySet = true;
                } else {
                    SetSeatPopupFlag(0, 1);
                    SetSeatPopupFlag(2, 1);
                    SetSeatPopupFlag(3, 1);
                    anySet = true;
                }
            } else {
                SetSeatPopupFlag(0, 1);
                SetSeatPopupFlag(1, 1);
                SetSeatPopupFlag(2, 1);
                if (car.climSeatFunc[3]) SetSeatPopupFlag(3, 1);
                anySet = true;
            }
            if (anySet) UpdateSeatheaterDisplayMode();
        }
    }
}

// 0x000b9970 VBAPProxy::RecieveVmfMsg
void VBAPProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (data == 0) {
        return;
    }
    if (grp == 0x70 && sub == 1 && len >= 2 && (data[0] == 0x67 || data[0] == 0x68)) {
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostVersionMsg(grp, sub, data, len);
        return;
    }
    if (grp == 0x70 && sub == 1 && len >= 2 && data[0] >= 0x16 && data[0] <= 0x1a) {
        const unsigned rows[] = {2,0,5,3,4};
        const unsigned limits[] = {2,2,3,3,4};
        const unsigned index = data[0] - 0x16;
        if (data[1] >= limits[index]) return;
        QMutexLocker lock(&m_unitLock);
        if (index == 1) {
            if (len < 3 || data[2] > 1) return;
            m_units[1] = data[2];
        }
        m_units[rows[index]] = data[1];
        lock.unlock();
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostSubsystemMsg(grp,sub,data,len);
        return;
    }
    if (grp == 0x70 && sub == 1 && len) {
        if (data[0] == 0x69 || data[0] == 0x6b) {
            VControlTask::Instance()->SetBapAckTimer(0, false);
        } else if (data[0] == 0x70) {
            if (!VDiagProxy::Instance()->ApplyAdaptation(grp, sub, data, len)) return;
            UpdateClimateFunctions();
            if (VDisplayTask* task = VDisplayTask::Instance()) task->PostCarAdaptation();
        } else if (data[0] == 0x4a && len >= 2) {
            if (VPowerProxy::Instance()->GetPlatformType() != 1) {
                QMutexLocker lock(&m_statusLock);
                m_car.drivingLock = data[1] != 0;
            }
        } else if (data[0] == 0x4b || data[0] == 0x59) {
            HandleOpsPopupCmd(data, len);
        } else if (data[0] == 0x4c) {
            HandleClimateDisplayMode(data, len);
        } else if (data[0] == 0x4d && len >= 3) {
            VDisplayProxy* disp = VDisplayProxy::Instance();
            if (data[1] == 1) {
                const uint8_t req = data[2];
                if (req == 1 || req == 2) {
                    if (!IsFpaAvailable()) {
                        OnSetBAPFpaPopUp(4, req);
                    } else {
                        OnSetBAPFpaPopUp(3, req);
                        QMutexLocker lock(&m_statusLock);
                        m_car.fpaPopupId = req;
                    }
                } else if (req == 0) {
                    uint8_t prevId = 0;
                    {
                        QMutexLocker lock(&m_statusLock);
                        prevId = static_cast<uint8_t>(m_car.fpaPopupId);
                    }
                    OnSetBAPFpaPopUp(4, prevId);
                }
                if (req != 0 &&
                    (disp->GetPopPageState(0x0e) == VDisplayProxy::kPopShown ||
                     disp->GetPopPageState(0x0b) == VDisplayProxy::kPopShown)) {
                    CloseOpsPopup();
                }
            } else if (data[1] == 2) {
                if (data[2] == 1 || data[2] == 2) {
                    {
                        QMutexLocker lock(&m_statusLock);
                        m_car.fpaPopupShown = true;
                    }
                    disp->ShowPopPage(0x0a);
                } else if (data[2] == 0) {
                    {
                        QMutexLocker lock(&m_statusLock);
                        m_car.fpaPopupShown = false;
                    }
                    if (VPageManager::Instance()->HasScreenEntry(0x0d)) {
                        disp->ClosePage(0xa9);
                    }
                    if (disp->GetPopPageState(8) == VDisplayProxy::kPopShown) {
                        disp->ClosePage(8);
                    }
                    disp->ClosePage(0x0a);
                }
            }
        } else {
            uint8_t follow_up = 0;
            uint8_t pers_req_cnt = 0;
            bool update_clim_fn = false;
            {
                QMutexLocker lock(&m_statusLock);
                const bool is_fsg = data[0] == 0x0a && len >= 4 && data[1] < 0x91;
                const uint8_t prev_status = is_fsg ? m_car.fsg[data[1]].status : 0;
                const uint8_t prev_detail = is_fsg ? m_car.fsg[data[1]].detail : 0;
                if (!DecodeCarStatus(data, len, &m_car)) return;
                if ((data[0] == 0x33 || data[0] == 0x34 || data[0] == 0x35) && len >= 8 && data[1] == 0) {
                    const time_t nowT = time(0);
                    struct tm nowTm;
                    memset(&nowTm, 0, sizeof(nowTm));
                    localtime_r(&nowT, &nowTm);
                    DecodeClimateTimerMode0(data + 2, nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday,
                                            nowTm.tm_hour, nowTm.tm_min,
                                            &m_car.climTimers[data[0] - 0x33]);
                }
                if (is_fsg && (m_car.fsg[data[1]].status != prev_status ||
                               m_car.fsg[data[1]].detail != prev_detail)) {
                    m_fsgChanged = true;
                }
                if (is_fsg || data[0] == 0x61) update_clim_fn = true;
                if (data[0] == 0x99 && len >= 6 && data[1] == 5) {
                    const uint16_t cnt = (static_cast<uint16_t>(data[4]) << 8) | data[5];
                    pers_req_cnt = cnt > 10 ? 10 : static_cast<uint8_t>(cnt);
                    follow_up = 5;
                } else if (data[0] == 0xa2 && len >= 6) {
                    if (data[1] == 5) follow_up = m_car.ssReasonCount == 0 ? 1 : 2;
                    else if (data[1] == 1 && m_car.ssReasonCount == 0) follow_up = 1;
                } else if (data[0] == 0xa3 && len >= 6 && data[1] == 5 && m_car.ssRestartCount != 0) {
                    follow_up = 3;
                } else if (data[0] == 0xa4 && len >= 6 && data[1] == 5 && m_car.ssProhibitCount != 0) {
                    follow_up = 4;
                }
            }
            if (update_clim_fn) UpdateClimateFunctions();
            if (data[0] == 0x44 && len >= 2 && (data[1] == 2 || data[1] == 3 || data[1] == 4)) {
                VDisplayProxy::Instance()->ShowPopPage(0x94);
            } else if (data[0] == 0xab && len >= 2) {
                VDisplayProxy* disp = VDisplayProxy::Instance();
                const uint8_t st = data[1];
                if (st >= 2 && st <= 4) {
                    disp->ClosePage(0xa5);
                }
                if (st == 3 || st == 4) {
                    bool showOp = false;
                    {
                        QMutexLocker lock(&m_statusLock);
                        if (m_persAction == 6 || m_persAction == 7) {
                            m_persAction = 0;
                            showOp = true;
                        }
                    }
                    if (showOp) {
                        disp->ShowPopPage(0xac);
                        disp->ClosePage(0xae);
                    }
                } else {
                    disp->ClosePage(0xac);
                }
            }
            if (data[0] == 0x0a && len >= 4 && data[1] < 0x91) {
                VPowerProxy* pwr = VPowerProxy::Instance();
                VDisplayProxy* disp = VDisplayProxy::Instance();
                CarStatus::Feature fsg35;
                {
                    QMutexLocker lock(&m_statusLock);
                    fsg35 = m_car.fsg[0x35];
                }
                if (ShouldShowClimateErrorPopup(pwr->GetPlatformType(), data[1], fsg35.status, fsg35.detail,
                                                pwr->GetErrorPopupOnceFlag(2))) {
                    disp->ShowPopPage(0x65);
                    pwr->ClearErrorPopupOnceFlag(2);
                }
                if (ShouldShowOpsErrorPopup(data[1], data[2], data[3], pwr->GetErrorPopupOnceFlag(1))) {
                    disp->ShowPopPage(0x66);
                    pwr->ClearErrorPopupOnceFlag(1);
                }
            }
            if (follow_up == 1) RequestStartStopProhibitReasons();
            else if (follow_up == 2) RequestStartStopStopReasonItems(0, 3);
            else if (follow_up == 3) RequestStartStopRestartReasonItems(0, 1);
            else if (follow_up == 4) RequestStartStopProhibitReasonItems(0, 3);
            else if (follow_up == 5) OnReqCarVsPersonalizationData(0, pers_req_cnt);
        }
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
        return;
    }
    if (grp == 0x7b && (sub == 6 || sub == 8 || sub == 11 || sub == 12)) {
        if (sub == 6) {
            if (len >= 3 && (data[2] == 1 || data[2] == 2)) m_keys_enabled = data[2] == 1;
            BapEolAction act = {};
            if (DecodeBapEolCmd(sub, data, len, &act) && act.push_screen_28) {
                VDisplayProxy::Instance()->PushPage(0x28);
            }
        } else if (sub == 8) {
            BapEolAction act = {};
            if (DecodeBapEolCmd(sub, data, len, &act)) {
                {
                    QMutexLocker lock(&m_statusLock);
                    if (act.update_eol_type) m_eolTestType = act.eol_type;
                    if (act.update_lcd_style) m_eolLcdStyle = act.lcd_style;
                    if (act.update_pattern) m_eolPattern = act.pattern;
                    if (act.update_gesture) m_eolGestureMode = act.gesture;
                }
                if (act.send_resp) OnSetBAPEolResponse(act.resp_type, act.resp_ok);
                VDisplayProxy* disp = VDisplayProxy::Instance();
                if (act.close_screen_27) disp->RemovePage(0x27);
                else if (act.push_screen_27) disp->PushPage(0x27);
                if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
                return;
            }
        }
        VControlTask* control = VControlTask::Instance();
        if (control) control->BAPsubsystemNotifyMsg(sub, data, len);
        return;
    }
    if (grp == kGrpBapEnv && sub == 0 && len >= 4) {
        const uint16_t speed = (static_cast<uint16_t>(data[0]) << 8) | data[1];
        const uint8_t limit = VDiagProxy::Instance()->GetSpeedLimit();
        const uint8_t hyst = VDiagProxy::Instance()->GetSpeedHyst();
        {
            QMutexLocker lock(&m_statusLock);
            m_car.vehicleSpeed = speed;
            if (hyst <= limit && limit != 0xff) {
                if (speed >= static_cast<uint16_t>(limit) * 100u || limit == 0xfe) {
                    m_car.speedDrivingLock = true;
                } else if (speed < static_cast<uint16_t>(limit - hyst) * 100u) {
                    m_car.speedDrivingLock = false;
                }
            }
        }
        UpdateClimateFunctions();
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
        return;
    }
    if (grp == kGrpBapEnv && sub == 2 && len >= 1) {
        {
            QMutexLocker lock(&m_statusLock);
            m_apsActive = data[0];
        }
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
        return;
    }
    if (grp == kGrpBapEnv && sub == 3 && len >= 3) {
        {
            QMutexLocker lock(&m_statusLock);
            m_cl_s = data[0];
            m_cl_15 = data[1];
            m_cl_58 = data[2];
        }
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
        return;
    }
    if (grp == kGrpBapEnv && sub == kEnvStatus) {
        BapExtTemp env = GetEnvStatus();
        if (!DecodeBapEnvStatus(data, len, &env)) {
            log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy: drop short 0xa2:0x05 (len %u)\n", len);
            return;
        }
        const uint8_t platform = VPowerProxy::Instance()->GetPlatformType();
        if (platform != 1) {
            // Stock marks the temperature invalid (0xff) only on platform 1;
            // the others store pData[3..4] at +0x234/+0x235 instead.
            env.invalid = false;
        }
        {
            QMutexLocker lock(&m_statusLock);
            m_env = env;
            m_env_p0 = data[0];
            m_env_p6 = data[6];
            if (platform != 1) {
                m_cl_58d = data[3];
                m_cl_58s = data[4];
            }
        }
        // TODO(phase3): night-mode changes go to CarPlay (0x0032ea34),
        // Android Auto (0x00384f00) and MirrorLink (0x000dd560).
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
        return;
    }
    if (grp == kGrpBapEnv && sub == kCarInfo && len >= 2) {
        m_country_valid = data[0];
        m_country = data[1];
        if (len >= 7) {
            QMutexLocker lock(&m_statusLock);
            m_car.carInfoFlag59c = data[5];
            m_car.carInfoFlag59d = data[6];
        }
        VDisplayProxy* display = VDisplayProxy::Instance();
        int lang;
        if (VehicleLanguageChanged(display->GetRegion(), VAppConnectProxy::Instance()->GetRegionMode(),
                                   m_country_valid, m_country, display->GetLanguage(), &lang)) {
            display->SetLanguage(lang);
        }
        if (len >= 4) {
            SetSystemBatteryLowWarningOnOff(data[2], data[3]);
        }
        // TODO(phase3): trunk / reverse state and version strings.
        return;
    }
    if (grp == kGrpBapEnv && sub == 7 && len >= 17) {
        QMutexLocker lock(&m_statusLock);
        memcpy(m_car.vin, data, 17);
        m_car.vin[17] = '\0';
        lock.unlock();
        if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
        return;
    }
    if (grp == kGrpBapEnv && sub == 9 && len >= 2 && data[0] == 1) {
        VDisplayProxy* display = VDisplayProxy::Instance();
        display->SetSafeCodeRawState(data[1]);
        if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
            if (data[1] == 0) {
                if (display->GetSafeCodeLockState() == 0) {
                    OnSendNetworkSafecodeLockState(0);
                } else {
                    display->SetSafeCodeUnlockSrc(1);
                    display->UnlockSafeCode();
                }
            } else if (data[1] == 1) {
                if (display->GetSafeCodeLockState() == 1) {
                    display->SetSafeCodeLockState(1);
                } else {
                    display->LockSafeCode();
                }
            }
        }
        return;
    }
    if (grp == kGrpBapEnv && sub == 9 && len >= 2 && data[0] == 5) {
        bool changed = false;
        {
            QMutexLocker lock(&m_statusLock);
            const bool active = data[1] != 0;
            changed = (m_car.persActive != active);
            m_car.persActive = active;
        }
        if (changed) {
            if (VDisplayTask* task = VDisplayTask::Instance()) task->PostBapMsg(grp, sub, data, len);
        }
        return;
    }
    // TODO(phase3): remaining 0x7b messages,
    // 0xa2 subs 0..4 and 7.., and the power 0x0c:0x04 hook.
    ProxyLogUnhandledOnce(&m_logged, "VBAPProxy", grp, sub);
}

// 0x000b71f4 VBAPProxy::SetSystemBatteryLowWarningOnOff
void VBAPProxy::SetSystemBatteryLowWarningOnOff(uint8_t warn1, uint8_t warn2) {
    VPowerProxy* pwr = VPowerProxy::Instance();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    const bool safecode_locked =
        disp->GetSafeCodeLockState() == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2;
    // DEVIATION: query VDisplayProxy's lock-free popup state (0x6b -> screen 0xbe,
    // 0x64 -> screen 0x93) instead of VPageManager::FindPage so VmfThread never
    // blocks on VPageManager::m_mutex during ShowPage rendering.
    const BatteryWarningAction act = EvaluateBatteryLowWarning(
        &m_batteryWarn, pwr->GetPowerState(), pwr->GetPlatformType(), pwr->GetIgnitionStatus(),
        warn1, warn2, safecode_locked,
        disp->GetPopPageState(0x6b) == VDisplayProxy::kPopShown,
        disp->GetPopPageState(0x64) == VDisplayProxy::kPopShown);
    if (act.show_64) disp->ShowPopPage(0x64);
    if (act.close_64) disp->ClosePage(0x64);
    if (act.close_6b) disp->ClosePage(0x6b);
    if (act.show_6b) disp->ShowPopPage(0x6b);
}

void VBAPProxy::RefreshBatteryLowWarning() {
    SetSystemBatteryLowWarningOnOff(m_batteryWarn.warn1, m_batteryWarn.warn2);
}

// 0x000b21b4 VBAPProxy::GetEolTestType
uint8_t VBAPProxy::GetEolTestType() const {
    QMutexLocker lock(&m_statusLock);
    return m_eolTestType;
}

// 0x000b21bc VBAPProxy::GetEolLcdStyle
uint8_t VBAPProxy::GetEolLcdStyle() const {
    QMutexLocker lock(&m_statusLock);
    return m_eolLcdStyle;
}

// 0x000b21c4 VBAPProxy::GetEolPattern
uint8_t VBAPProxy::GetEolPattern() const {
    QMutexLocker lock(&m_statusLock);
    return m_eolPattern;
}

// 0x000b21cc VBAPProxy::GetEolGestureMode
uint8_t VBAPProxy::GetEolGestureMode() const {
    QMutexLocker lock(&m_statusLock);
    return m_eolGestureMode;
}

// 0x000b21d4 VBAPProxy::OnSetBAPEolResponse
void VBAPProxy::OnSetBAPEolResponse(uint8_t type, uint8_t ok) {
    uint8_t msg[6] = {};
    BuildBapEolResponse(type, ok, msg);
    log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy::OnSetBAPEolResponse");
    printlog(3, "INFO", "control_logic/subsystem/bap/vbapproxy.cpp", "OnSetBAPEolResponse", 0x16c3,
             " ==== HMI ==== INFO: VBAPProxy::OnSetBAPEolResponse");
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000b1f0c VBAPProxy::GetClS
uint8_t VBAPProxy::GetClS() const {
    QMutexLocker lock(&m_statusLock);
    return m_cl_s;
}

// 0x000b1f14 VBAPProxy::GetCl15
uint8_t VBAPProxy::GetCl15() const {
    QMutexLocker lock(&m_statusLock);
    return m_cl_15;
}

// 0x000b1f1c VBAPProxy::GetCl58
uint8_t VBAPProxy::GetCl58() const {
    QMutexLocker lock(&m_statusLock);
    return m_cl_58;
}

// 0x000b1f24 VBAPProxy::GetCl58d
uint8_t VBAPProxy::GetCl58d() const {
    QMutexLocker lock(&m_statusLock);
    return m_cl_58d;
}

// 0x000b1f2c VBAPProxy::GetCl58s
uint8_t VBAPProxy::GetCl58s() const {
    QMutexLocker lock(&m_statusLock);
    return m_cl_58s;
}

// 0x000b1f34 VBAPProxy::GetLightSensor
uint8_t VBAPProxy::GetLightSensor() const {
    QMutexLocker lock(&m_statusLock);
    return m_env_p0;
}

// 0x000b1fb8 VBAPProxy::GetDate
void VBAPProxy::GetDate(uint8_t out[7]) const {
    if (!out) return;
    QMutexLocker lock(&m_statusLock);
    memcpy(out, m_date, sizeof(m_date));
}
