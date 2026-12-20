// Stock source: control_logic/subsystem/bap/vbapproxy.cpp
#include "control_logic/subsystem/bap/vbapproxy.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/vcontroltask.h"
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
VBAPProxy::VBAPProxy() : m_env_p0(0), m_env_p6(0), m_country_valid(0), m_country(0), m_keys_enabled(false), m_logged(false) {
    // TODO(phase3): the ~0x970-byte vehicle state block.
    for (unsigned i = 0; i < 6; ++i) m_units[i] = 0;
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
    if (grp == 0x7b && (sub == 6 || sub == 11 || sub == 12)) {
        if (sub == 6 && len >= 3 && (data[2] == 1 || data[2] == 2)) m_keys_enabled = data[2] == 1;
        VControlTask* control = VControlTask::Instance();
        if (control) control->BAPsubsystemNotifyMsg(sub, data, len);
        return;
    }
    if (grp == kGrpBapEnv && sub == kEnvStatus) {
        BapExtTemp env = m_env;
        if (!DecodeBapEnvStatus(data, len, &env)) {
            log_simple("INFO", " ==== HMI ==== INFO: VBAPProxy: drop short 0xa2:0x05 (len %u)\n", len);
            return;
        }
        if (VPowerProxy::Instance()->GetPlatformType() != 1) {
            // Stock marks the temperature invalid (0xff) only on platform 1;
            // the others store pData[3..4] at +0x234/+0x235 instead.
            // TODO(phase3): platform 2 reads the temperature from +0x59e
            // (0x000b6cc8).
            env.invalid = false;
        }
        m_env = env;
        m_env_p0 = data[0];
        m_env_p6 = data[6];
        // TODO(phase3): night-mode changes go to CarPlay (0x0032ea34),
        // Android Auto (0x00384f00) and MirrorLink (0x000dd560).
        return;
    }
    if (grp == kGrpBapEnv && sub == kCarInfo && len >= 2) {
        m_country_valid = data[0];
        m_country = data[1];
        VDisplayProxy* display = VDisplayProxy::Instance();
        int lang;
        if (VehicleLanguageChanged(display->GetRegion(), VAppConnectProxy::Instance()->GetRegionMode(),
                                   m_country_valid, m_country, display->GetLanguage(), &lang)) {
            display->SetLanguage(lang);
        }
        // TODO(phase3): BEM battery warnings, trunk / reverse state and version strings.
        return;
    }
    // TODO(phase3): 0x70:0x01 vehicle status (~80 pData[0] cases), 0x7b,
    // 0xa2 subs 0..4 and 7.., and the power 0x0c:0x04 hook.
    ProxyLogUnhandledOnce(&m_logged, "VBAPProxy", grp, sub);
}
