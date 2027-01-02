// Stock source: control_logic/subsystem/power/vpowerproxy.cpp
//
// Phase 2 ports the parts the boot / App-Connect screens need: the TX
// messages, the stored power state and the RUN path that brings the HMI up.
// The rest of RecieveVmfMsg (0x0005bab4 is ~2,300 lines of camera, phone,
// CarPlay and popup reactions) is marked TODO(phase3) where it sits.
#include "control_logic/subsystem/power/vpowerproxy.h"

#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/vdisplaytask.h"
#include <dirent.h>
#include <string.h>

#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/vcontroltask.h"

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

#define POWER_LOG(func, line, ...)                                                                   \
    do {                                                                                             \
        log_simple("INFO", __VA_ARGS__);                                                             \
        printlog(3, "INFO", "control_logic/subsystem/power/vpowerproxy.cpp", func, line, __VA_ARGS__); \
    } while (0)

namespace {

// 0x00969958 kPowerGroups
const uint8_t kPowerGroups[5] = {0x6e, 0x0d, 0x0e, 0x74, 0x0c};

const uint8_t kGrpPowerAgentOut = 0x0c;
const uint8_t kGrpPower0d = 0x0d;
const uint8_t kGrpPower0e = 0x0e;
const uint8_t kGrpHmiPowerIn = 0x6e;
const uint8_t kGrpVipHmi = 0x74;
const uint8_t kAudioModeFm = 1;  // tuner audio modes (0x0005c340)
const uint8_t kAudioModeAm = 2;

const uint8_t kPaOutModeChg = 0x01;
const uint8_t kPaOutWakeUpReason = 0x02;
const uint8_t kPaOutDevSts = 0x04;
const uint8_t kPaOutVrmInfo = 0x06;
const uint8_t kPaOutTimeDisplay = 0x09;
const uint8_t kPaOutRvcCoded = 0x0d;
const uint8_t kPaOutDiscStatus = 0x0f;  // name is ours
const uint8_t kPaOutBtCoding = 0x12;    // name is ours
const uint8_t kWakeStateNotify = 200;

const uint8_t kPwrStateRun = 3;
const uint8_t kPwrStateTempOn = 6;
const uint8_t kPwrStateIgnOn = 0x0c;

const uint8_t kPopPageTempProtect = 0x6d;
const int kNoRecoverPage = 0xff;

class NullPowerNotifySink : public IPowerNotifySink {
public:
    virtual void PowersubsystemNotifyMsg(uint8_t, uint8_t, const uint8_t*, uint16_t) {}
};

NullPowerNotifySink g_nullPowerSink;
VPowerProxy* g_powerProxy = 0;

// 0x0096995d g_firstNetworkStart
bool g_firstNetworkStart = true;

// 0x0096995e g_firstWakeReason
// Set until the first PA_OUT_WAKE_UP_REASON arrives. Name is ours.
bool g_firstWakeReason = true;

bool IsRunMode(uint8_t mode) {
    return mode == kPwrStateRun || mode == kPwrStateTempOn || mode == kPwrStateIgnOn;
}

} // namespace

// 0x00055d48 VPowerProxy::VPowerProxy
// Only the members phase 2 reads; stock zeroes ~160 bytes of state.
VPowerProxy::VPowerProxy()
    : m_notify_sink(&g_nullPowerSink),
      m_hmi_run(0),
      m_startup_state(0),
      m_power_state(0),
      m_run_state(0),
      m_grp0d_0(2),
      m_grp0d_1(0),
      m_aux_mode(0),
      m_key_wake(0),
      m_disc_status(0),
      m_hmi_ready(0),
      m_sd_slot_status(0),
      m_running_init(0),
      m_audio_mode(0),
      m_acc_status(0),
      m_ignition_status(0),
      m_brightness_day(0),
      m_brightness_night(0),
      m_versions(),
      m_platform_type(0),
      m_platform_sub(0),
      m_backlight_on(0),
      m_vehicleModel(19), m_zeroCoding(false),
      m_vrm_info(0x11),
      m_coding_flag88(0),
      m_rvc_coded(1),
      m_temp_protect(0),
      m_remote_wake(0),
      m_phone_wake(0),
      m_ign_mode_c(0),
      m_bt_coding(1),
      m_bt_coding_raw(1),
      m_bt_coding_received(false),
      m_recover_page(kNoRecoverPage),
      m_ecall_mute(0),
      m_first_wake_reason(0xff),
      m_safecode_hour_mode_disable(0xff),
      m_err_flag_ac(1),
      m_err_flag_ad(1),
      m_err_flag_ae(1),
      m_wake_reason(0),
      m_temp_mode(0),
      m_temp_disp(0),
      m_temp_mech(0),
      m_standby_timer(0),
      m_power_save_timer(0),
      m_power_down_delay_timer(0),
      m_auto_reset_count(0),
      m_manual_reset_count(0),
      m_hw_info(0),
      m_hour_mode_timer(0),
      m_phone_timer(0),
      m_mem_total_mb(0),
      m_mem_used_mb(0),
      m_prev_temp_state(2),
      m_handover_time(0),
      m_saved_handover_ticks(0) {
    m_time_flags[0] = m_time_flags[1] = m_time_flags[2] = 0;
}

// 0x00055fd4 VPowerProxy::Instance
VPowerProxy* VPowerProxy::Instance() {
    if (g_powerProxy == 0) {
        g_powerProxy = new VPowerProxy();
    }
    return g_powerProxy;
}

// 0x0005601c VPowerProxy::Init
void VPowerProxy::Init() {
    RegisterVmfGroup(kPowerGroups, sizeof(kPowerGroups));
}

void VPowerProxy::SetPowerNotifySink(IPowerNotifySink* sink) {
    m_notify_sink = sink != 0 ? sink : &g_nullPowerSink;
}

// 0x00056040 VPowerProxy::SendWakeStateToPowerAgent
void VPowerProxy::SendWakeStateToPowerAgent(int wake_state) {
    const uint8_t msg[6] = {0x0b, 0x01, 0x00, 0x02, 0x6e, static_cast<uint8_t>(wake_state)};
    POWER_LOG("SendWakeStateToPowerAgent", 0xa53,
              " ==== HMI ==== INFO: VPowerProxy::SendWakeStateToPowerAgent wakeState=%d", wake_state);
    if (!SendVmfMsg(msg, sizeof(msg))) {
        // DEVIATION: stock logs only the line above, sent or not. The first
        // IgdtSwap usually reports wake state 2 before VmfThread::start()
        // has connected (handle -1); the 0x81 audio mode sends it again.
        log_simple("INFO", " ==== HMI ==== INFO: VPowerProxy::SendWakeStateToPowerAgent wakeState=%d not sent\n",
                   wake_state);
    }
}

// 0x000567a0 VPowerProxy::SetBacklightOnOFF
void VPowerProxy::SetBacklightOnOFF(uint8_t on) {
    uint8_t vip_state = 5;  // display off
    if (on == 1) {
        // While the over-temperature popup logic owns the display, only turn
        // it on when that popup is up.
        if (m_temp_protect != 0 && VDisplayProxy::Instance()->GetPopPageState(kPopPageTempProtect) != 1) {
            return;
        }
        vip_state = 4;  // display on
    }
    const uint8_t msg[5] = {0x8f, 0x27, 0x00, 0x01, vip_state};
    // STOCK-QUIRK: log_simple gets no argument for its %d.
    log_simple("INFO", " ==== HMI ==== INFO: VPowerProxy::onSendDisplayOnToVIP pData[5]=%d", vip_state);
    printlog(3, "INFO", "control_logic/subsystem/power/vpowerproxy.cpp", "SetBacklightOnOFF", 0xbb9,
             " ==== HMI ==== INFO: VPowerProxy::onSendDisplayOnToVIP pData[5]=%d", vip_state);
    SendVmfMsg(msg, sizeof(msg));
    m_backlight_on = on;
}

// 0x00056950 VPowerProxy::SetHMIOn
// STOCK-QUIRK: stock has no caller of SetHMIOn (no BL to it and no pointer
// to it in opt/hmi); RUN is handled inline in RecieveVmfMsg.
void VPowerProxy::SetHMIOn() {
    SetBacklightOnOFF(1);
    m_hmi_run = 1;
    VAudioProxy* audio = VAudioProxy::Instance();
    audio->OnBuildConnectionReq(audio->GetAudioMode());
    VDisplayProxy::Instance()->SetMainPage(audio->GetAudioMode(), 0);
    VDisplayProxy::Instance()->NotifyHmiOn();
    POWER_LOG("SetHMIOn", 0xc14, " ==== HMI ==== INFO: VPowerProxy::SetHMIOn ");
}

// 0x000568cc VPowerProxy::SetHMIOff
void VPowerProxy::SetHMIOff() {
    m_hmi_run = 0;
    SetBacklightOnOFF(0);
    VAudioProxy* audio = VAudioProxy::Instance();
    audio->OnOffConnectionReq(audio->GetAudioMode());
    POWER_LOG("SetHMIOff", 0xc04, " ==== HMI ==== INFO: VPowerProxy::SetHMIOff ");
}

// 0x00056a7c VPowerProxy::RestoreBacklight
// Name is ours.
void VPowerProxy::RestoreBacklight() {
    if (m_temp_protect != 0 && VDisplayProxy::Instance()->GetPopPageState(kPopPageTempProtect) != 1) {
        return;
    }
    SetBacklightOnOFF(1);
    // TODO(phase3): with the HMI running stock also refreshes popup 0x13
    // (0x0004ffa4).
}

// 0x00056ad4 VPowerProxy::TurnOnBacklightDirect
void VPowerProxy::TurnOnBacklightDirect() {
    SetBacklightOnOFF(1);
}

// 0x00056a00 VPowerProxy::TurnOffBacklightForPopup
// Name is ours.
void VPowerProxy::TurnOffBacklightForPopup() {
    SetBacklightOnOFF(0);
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->ScheduleBacklight(0);
    if (m_power_state != kPwrStateRun && m_power_state != kPwrStateTempOn && m_power_state != kPwrStateIgnOn) {
        if (VPageManager::Instance()->GetCurrentScreen() != 0x26) {
            display->InsertPage(0x13);
        }
    }
}

// 0x0005b520 VPowerProxy::RecoverSetupMainPage
void VPowerProxy::RecoverSetupMainPage() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    // Stock 0x5b670 clears the retained setup flag on normal recovery.
    VPSSProxy* pss = VPSSProxy::Instance();
    if (!m_phone_wake && pss->GetSetupField(kSetupActive)) pss->SetSetupField(kSetupActive, 0);
    const int main_page = display->GetMainPage();
    const int cur_page = display->GetCurDisplayPage();
    POWER_LOG("RecoverSetupMainPage", 0x1dac,
              " ==== HMI ==== INFO: =========wangqin cur main = %d, cur display = %d", main_page, cur_page);
    if (main_page == cur_page) {
        // TODO(phase3): stock re-inserts the page when the page cache
        // (0x00051c8c) and 0x00061220 say it was dropped; Android Auto (5)
        // gets its projection state refreshed.
        return;
    }
    const int audio_mode = VAudioProxy::Instance()->GetAudioMode();
    if ((audio_mode == 1 || audio_mode == 2) && main_page == 2) {
        display->InsertPage(1);  // radio audio on the media page -> Tuner
        return;
    }
    const bool media_audio = (audio_mode >= 3 && audio_mode <= 8) || audio_mode == 0x10;
    if (media_audio && main_page == 1) {
        display->InsertPage(2);  // media audio on the Tuner page -> Media
        return;
    }
    if (main_page == 5 || main_page == 6 || main_page == 7 || main_page == 10) {
        // TODO(phase3): Android Auto / CarLife / CarPlay / MirrorLink pages
        // depend on their projection session state.
        return;
    }
    display->InsertPage(main_page);
}

// 0x000575fc VPowerProxy::GetIgnitionStatus
uint8_t VPowerProxy::GetIgnitionStatus() const {
    return m_ignition_status;
}

// 0x00056524 VPowerProxy::SendActiveCallHandoverAck
void VPowerProxy::SendActiveCallHandoverAck() {
    const uint8_t msg[5] = {0x8f, 0x2e, 0x01, 0x00, 0x01};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005656c VPowerProxy::RequestShutdownRadio
void VPowerProxy::RequestShutdownRadio() {
    uint8_t msg[6];
    BuildSafeCodeShutdownRadioMsg(msg);
    POWER_LOG("RequestShutdownRadio", 0xb52,
              " ==== HMI ==== INFO: VPowerProxy::RequestShutdownRadio pData[4]=%d,pData[5]=%d", msg[4], msg[5]);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00056614 VPowerProxy::RequestDisableHourMode
void VPowerProxy::RequestDisableHourMode(bool disable) {
    uint8_t msg[6];
    BuildSafeCodeDisableHourModeMsg(disable, msg);
    POWER_LOG("RequestDisableHourMode", 0xb69,
              " ==== HMI ==== INFO: VPowerProxy::RequestDisableHourMode pData[4]=%d,pData[5]=%d", msg[4], msg[5]);
    SendVmfMsg(msg, sizeof(msg));
}

// Stock 0x000566c8 (inlined in 0x00051b08): VPowerProxy::SetSafeCodeHourModeDisable
void VPowerProxy::SetSafeCodeHourModeDisable(bool disable) {
    m_safecode_hour_mode_disable = disable ? 1 : 0;
    if (m_power_state == kPwrStateTempOn) {
        RequestDisableHourMode(disable);
    }
}

// 0x0005b4bc VPowerProxy::SetSavedHandoverTicks
void VPowerProxy::SetSavedHandoverTicks(uint32_t ticks) {
    m_saved_handover_ticks = ticks;
}

// 0x0005ab8c VPowerProxy::PqVehicleModel
static uint8_t PqVehicleModel(int model) {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (model < 1 || model > 26) return 19;
    if (model == 7 && (region == 1 || region == 2)) return 19;
    if ((model == 6 || (model >= 20 && model <= 22)) && region == 2) return 19;
    if ((model == 8 || model == 9 || model == 11 || model == 12) && region != 0) return 19;
    return model;
}

// 0x0005ad80 VPowerProxy::SetVehicleCoding
void VPowerProxy::SetVehicleCoding(uint8_t coding) {
    m_zeroCoding = (coding & 0x3f) == 0;
    if (m_zeroCoding) {
        const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x10, 0x10};
        SendVmfMsg(msg, sizeof(msg));
    } else {
        m_vehicleModel = PqVehicleModel(coding & 0x3f);
    }
}

// 0x0005ab70 VPowerProxy::GetVehicleModel
uint8_t VPowerProxy::GetVehicleModel() const {
    if (m_platform_type != 2) return m_vehicleModel;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const bool sub = VAppConnectProxy::Instance()->GetSubMode() == 1;
    switch (m_vrm_info) {
    case 0x32: case 0x33: case 0x34: return m_vrm_info - 0x31;
    case 0x35: return region != 2 && !sub ? 4 : 17;
    case 0x36: case 0x37: return region != 0 && region != 2 ? m_vrm_info - 0x31 : 17;
    case 0x38: return 8;
    case 0x39: case 0x3a: return region == 0 ? m_vrm_info - 0x30 : 17;
    case 0x3e: return 11;
    case 0x43: return region != 2 && !sub ? 7 : 17;
    case 0x44: case 0x45: return m_vrm_info - 0x38;
    case 0x46: return region == 2 ? 14 : 17;
    case 0x47: case 0x48: return region == 0 ? m_vrm_info - 0x38 : 17;
    case 0x4b: return region != 2 && !sub ? 19 : 17;
    case 0x4c: return region == 0 ? 20 : 17;
    case 0x4d: case 0x4e: case 0x4f: case 0x50: return sub ? m_vrm_info - 0x38 : 17;
    case 0x51: return region == 0 ? 25 : 17;
    case 0x52: return sub ? 17 : 26;
    default: return 17;
    }
}

// 0x0005a0a0 VPowerProxy::GetPlatformType
uint8_t VPowerProxy::GetPlatformType() const {
    return m_platform_type;
}

// 0x0005b9d4 VPowerProxy::GetPlatformSub
uint8_t VPowerProxy::GetPlatformSub() const {
    return m_platform_sub;
}

// Stock 0x0005a0a8 (no decompile export).
bool VPowerProxy::IsAccOn() const {
    return m_acc_status != 0;
}

// Stock 0x0005a3a4 (no decompile export).
uint8_t VPowerProxy::GetBtCodingFlags() const {
    return m_bt_coding;
}

void VPowerProxy::RecomputeBtCoding() {
    if (!m_bt_coding_received) return;
    const int region = m_platform_type == 1 ? VAppConnectProxy::Instance()->GetRegionMode() : 0;
    if (m_platform_type == 2 || (m_platform_type == 1 && (region == 1 || region == 2))) {
        m_bt_coding = m_bt_coding_raw;
    } else {
        m_bt_coding = 1;
    }
}

// 0x0005a0b8 VPowerProxy::IsHMIOn
uint8_t VPowerProxy::IsHMIOn() const {
    return m_backlight_on;
}

// 0x0005a39c VPowerProxy::GetRvcCoded
uint8_t VPowerProxy::GetRvcCoded() const {
    return m_rvc_coded;
}

// 0x0005a394 VPowerProxy::SetRvcCoded
void VPowerProxy::SetRvcCoded(uint8_t coded) {
    m_rvc_coded = coded;
}

// 0x0005a680 VPowerProxy::CheckBacklightAfterCamera
int VPowerProxy::CheckBacklightAfterCamera() {
    if (m_remote_wake != 0 || m_phone_wake != 0) return 0;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (m_power_state == 3 || m_power_state == 6 || m_power_state == 12) {
        if (!display->ScreenOffEnabled()) return 0;
        display->ScheduleBacklight(300);
        return 1;
    }
    if (m_power_state == 7) {
        if (!VBAPProxy::Instance()->IsClimatePopupShown()) {
            display->ForceClosePage(0x8d);
            VBAPProxy::Instance()->CloseFpaPopup();
            SetHMIOff();
            return 1;
        }
    }
    return 1;
}

// 0x0005a3ec VPowerProxy::SetStartupDone
void VPowerProxy::SetStartupDone(uint8_t state) {
    m_startup_state = state;
}

// 0x0005a3f4 VPowerProxy::find_usb_by_name
bool VPowerProxy::HasUsbDevice() const {
    DIR* dir = opendir("/dev");
    if (!dir) return true;
    const bool ipod = VAppConnectProxy::Instance()->GetRegionMode() != 0;
    int count = 0;
    while (dirent* entry = readdir(dir)) {
        if (!strncmp(entry->d_name, "usbdev1.", 8) || (ipod && !strncmp(entry->d_name, "ipodout0", 8)))
            ++count;
    }
    closedir(dir);
    return count >= 2;
}

// 0x000563bc VPowerProxy::GetAuxMode
uint8_t VPowerProxy::GetAuxMode() const {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2 && m_platform_type == 1) {
        return 1;
    }
    return m_aux_mode;
}

// 0x0005a068 VPowerProxy::GetPowerState
uint8_t VPowerProxy::GetPowerState() const {
    return m_power_state;
}

// 0x0005a070 VPowerProxy::GetTimeDisplayFlags
void VPowerProxy::GetTimeDisplayFlags(uint8_t* f0, uint8_t* f1, uint8_t* f2) const {
    if (f0 == 0 || f1 == 0 || f2 == 0) {
        return;
    }
    *f0 = m_time_flags[0];
    *f1 = m_time_flags[1];
    *f2 = m_time_flags[2];
}

// 0x0005b510 VPowerProxy::GetRecoverPage
// Name is ours.
int VPowerProxy::GetRecoverPage() const {
    QMutexLocker lock(&m_version_lock);
    return m_recover_page;
}

// 0x0005b518 VPowerProxy::SetRecoverPage
// Name is ours.
void VPowerProxy::SetRecoverPage(int page) {
    QMutexLocker lock(&m_version_lock);
    m_recover_page = page;
}

// 0x0005a88c VPowerProxy::GetPhoneWakeFlag
// Name is ours.
uint8_t VPowerProxy::GetPhoneWakeFlag() const {
    return m_phone_wake;
}

// 0x00057604 VPowerProxy::onSendBTTelStatusToVIP
void VPowerProxy::SendBtTelephoneStatus(uint8_t state) {
    const uint8_t msg[] = {0x8f, 0x27, 0, 2, 8, state};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005b8a0 VPowerProxy::GetECallMuteStatus
bool VPowerProxy::GetECallMuteStatus() const {
    return __sync_fetch_and_add(&m_ecall_mute, 0) == 1;
}


// 0x0005a850 VPowerProxy::GetRemoteWakeFlag
// Name is ours.
uint8_t VPowerProxy::GetRemoteWakeFlag() const {
    return m_remote_wake;
}

// 0x0005a858 VPowerProxy::SetBtCallInterrupt
void VPowerProxy::SetBtCallInterrupt(bool active) {
    m_remote_wake = active;
}

// 0x0005b9cc VPowerProxy::GetTempProtect
// Name is ours.
uint8_t VPowerProxy::GetTempProtect() const {
    return m_temp_protect;
}

// 0x0005b950 VPowerProxy::GetErrorPopupOnceFlag
// Name is ours.
uint8_t VPowerProxy::GetErrorPopupOnceFlag(int type) const {
    if (type == 1) return m_err_flag_ad;
    if (type == 2) return m_err_flag_ae;
    if (type == 0) return m_err_flag_ac;
    return 1;
}

void VPowerProxy::ClearErrorPopupOnceFlag(int type) {
    if (type == 1) m_err_flag_ad = 0;
    else if (type == 2) m_err_flag_ae = 0;
    else if (type == 0) m_err_flag_ac = 0;
}

// TODO(phase4): VPSSProxy::RecieveVmfMsg (0x001c5a90) calls this with byte
// +0x15 of its PSS coding block; that block is not decoded yet, so the flag
// stays 0.
// 0x000574cc VPowerProxy::SetCodingFlag88
void VPowerProxy::SetCodingFlag88(const uint8_t* coding_byte) {
    if (coding_byte) m_coding_flag88 = (uint8_t)((*coding_byte & 2) >> 1);
}

// 0x000574e4 VPowerProxy::GetCodingFlag88
uint8_t VPowerProxy::GetCodingFlag88() const {
    return m_coding_flag88;
}

// 0x000560f8 VPowerProxy::SendHeartbeatToPowerAgent
// Name is ours.
void VPowerProxy::SendHeartbeatToPowerAgent(uint8_t status, uint8_t reason) {
    const uint8_t msg[7] = {0x0b, 0x02, 0x00, 0x03, 0x6e, status, reason};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000561ec VPowerProxy::GetPwrCurStateToPowerAgent
void VPowerProxy::GetPwrCurStateToPowerAgent() {
    const uint8_t msg[7] = {0x0b, 0x03, 0x00, 0x03, 0x0c, 0x01, 0x02};
    POWER_LOG("GetPwrCurStateToPowerAgent", 0xa94, " ==== HMI ==== INFO: VPowerProxy::GetPwrCurStateToPowerAgent ");
    SendVmfMsg(msg, sizeof(msg));
}

// Part of 0x0005bab4: the RUN / TEMP_ON / IGN branch of PA_OUT_MODE_CHG.
bool VPowerProxy::HandleRunMode(uint8_t mode) {
    m_run_state = mode;
    VBAPProxy::Instance()->OnSetBAPHMIStartUp();
    m_ign_mode_c = mode == kPwrStateIgnOn;
    PowerRunFlags flags = {m_startup_state, m_hmi_run, m_running_init};
    const PowerRunAction action = EvaluatePowerRunMode(&flags, VAudioProxy::Instance()->GetAudioMode());
    m_hmi_run = flags.hmi_run;
    m_running_init = flags.running_init;
    // TODO(phase3): RUN <-> TEMP_ON <-> IGN switches re-check phone /
    // CarPlay call pages (0x0005d7a4..0x0005d7e4).
    if (action != kPowerRunShowMainPage) {
        // No audio mode from the VIP yet: the 0x81 audio mode sets it and
        // asks pwr_agent for the power state again (GetPwrCurStateToPowerAgent),
        // whose RUN reply comes back here.
        return false;
    }
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (display->GetSafeCodeLockState() == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        display->ShowSafeCodeIfLocked();
    }
    // TODO(phase3): App-Connect region 2 page refresh (0x00054038), BT /
    // CarPlay call recovery and the rear-view camera checks
    // (0x0005c1f8..0x0005c2c0) come here in stock.
    VAudioProxy* audio = VAudioProxy::Instance();
    const uint8_t audio_mode = audio->GetAudioMode();
    if (audio_mode == 0x0c) {
        // TODO(phase3): CarPlay audio re-selects its channel by session state.
    } else {
        audio->OnBuildConnectionReq(audio_mode);
    }
    // TODO(phase3): stock picks App-Connect / MirrorLink / Android Auto pages
    // (0x0005c300..0x0005c340) for main pages 5..10.
    RecoverSetupMainPage();
    // TODO(phase3): stock refreshes popups 0x13 / 0x12 here (0x0004ffa4).
    // With the tuner as source, the tuner status is queried again (0x0005c340).
    if (audio_mode == kAudioModeFm || audio_mode == kAudioModeAm) {
        VAMFMProxy* amfm = VAMFMProxy::Instance();
        amfm->OnGetCurrentInfoOpera();
        amfm->OnGetTunerListOpera();
        amfm->OnGetSeekmodeOpera();
    }
    VDisplayProxy::Instance()->UpdateBacklight();
    SetBacklightOnOFF(1);  // 0x00056ad4 is only this call
    // TODO(phase3): pending popup (VDisplayProxy +0xd4) and BAP 0x000b4ecc.
    return true;
}

// Part of 0x0005bab4: PA_OUT_MODE_CHG.
bool VPowerProxy::HandleModeChange(const uint8_t* data, uint16_t len) {
    uint8_t mode = 0;
    if (!DecodePowerModeChange(data, len, &mode)) {
        return true;
    }
    POWER_LOG("RecieveVmfMsg", 0x248, " ==== HMI ==== INFO: VPowerProxy::POWER_AGENT_OUT->PA_OUT_MODE_CHG %d", mode);
    if (mode == 11 || ((mode == 2 || mode == 7) && m_startup_state != 1 && mode != m_power_state))
        VAudioProxy::Instance()->SetAudioFlag49(1);
    m_power_state = mode;
    // Stock 0x0005bab4: refresh power-agent state on every PA_OUT_MODE_CHG.
    onSendRequestClockDate();
    onSendGetDateTimeValidStatus();
    onSendGetFlatformType();
    onSendGetVersionInfo();
    onSendGetDeviceStatus();
    // TODO(phase3): BAP status-line refresh (0x000b7710), CarPlay / CarLife /
    // Android Auto standby messages (0x0005ba34) and the climate popup close.
    if (mode == 7) VBAPProxy::Instance()->OnSetBAPHMIStartUp();
    if (VDisplayTask* task = VDisplayTask::Instance()) task->PostVersionMsg(kGrpPowerAgentOut, kPaOutModeChg, data, len);
    if (IsRunMode(mode)) {
        if (mode == kPwrStateTempOn && m_run_state != kPwrStateTempOn) {
            VDisplayProxy* display = VDisplayProxy::Instance();
            if (display->GetSafeCodeLockState() == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 &&
                display->GetSafeCodeLockingFlag() != 0 && m_safecode_hour_mode_disable != 0xff) {
                RequestDisableHourMode(m_safecode_hour_mode_disable != 0);
            }
        }
        return HandleRunMode(mode);
    }
    // TODO(phase3): STANDBY (2), USER_OFF (7), OFF (8/9), DEMO (10) and
    // ONE_MINUTE (11) close pages, mute and dim the display.
    if (mode == 2 && m_acc_status == 0) {
        VBTProxy* bt = VBTProxy::Instance();
        VDisplayProxy* display = VDisplayProxy::Instance();
        if (bt->IsReminderEnabled() && bt->GetHfpConnectState() != 0 &&
            display->GetPopPageState(0x2a) != VDisplayProxy::kPopShown) {
            display->ShowPopPage(0x2a);
        }
    }
    return true;
}

// 0x0005a650 VPowerProxy::ClearShutdownTimerAndOff
void VPowerProxy::ClearShutdownTimerAndOff() {
    if (m_startup_state == 1) {
        const uint8_t msg[6] = {0x0b, 0x04, 0x00, 0x02, 0x06, 0x00};
        SendVmfMsg(msg, sizeof(msg));
    }
    TurnOffBacklightForPopup();
}

// 0x000576b0 VPowerProxy::VIPKeyControl
void VPowerProxy::VIPKeyControl(uint8_t key) {
    VControlTask* control = VControlTask::Instance();
    if (control && (key == 0x57 || key == 0x58)) control->PostVolumeKey(key == 0x57 ? 2 : 3, 1);
    if (key == 0x6b || key == 0xeb) VAudioProxy::Instance()->RecoverAudioMode();
    if (key == 0x60 || key == 0xe0) {
        VBTProxy* bt = VBTProxy::Instance();
        if (bt->GetHfpConnectState() != 0 && bt->IsVoiceAvailable()) {
            if (bt->GetCallNum() != 0 && !bt->IsVoiceDialActive()) return;
            if (!bt->IsVoiceDialActive()) {
                bt->OnBTReqVoiceDialCmd();
            } else {
                bt->OnBTDeactiveVoiceDialCmd();
            }
        } else {
            VDisplayProxy::Instance()->ShowPopPage(0x8a);
        }
    }
}

// 0x0005bab4 VPowerProxy::RecieveVmfMsg
void VPowerProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (data == 0) {
        return;
    }
    if (grp == kGrpPowerAgentOut) {
        if (sub == kPaOutModeChg) {
            if (!HandleModeChange(data, len)) {
                return;
            }
        } else if (sub == kPaOutWakeUpReason && len >= 2) {
            POWER_LOG("RecieveVmfMsg", 0x664, " ==== HMI ==== INFO: VPowerProxy::PA_OUT_WAKE_UP_REASON %d, %d", data[0],
                      data[1]);
            if (g_firstWakeReason) {
                m_first_wake_reason = data[1];
                g_firstWakeReason = false;
            }
            // TODO(phase3): eject-key and phone wake (8/9) set the call-page
            // recovery flag (+0x91).
            m_wake_reason = data[0];
        } else if (sub == kPaOutDevSts) {
            PowerDevStatus dev;
            if (DecodePowerDevStatus(data, len, &dev)) {
                const uint8_t prev_ign = m_ignition_status;
                const uint8_t prev_acc = m_acc_status;
                if (dev.ignition_status == 0 && prev_ign == 1) {
                    VDisplayProxy* display = VDisplayProxy::Instance();
                    VBAPProxy* bap = VBAPProxy::Instance();
                    bap->CloseFpaPopup();
                    if (display->GetPopPageState(0x0f) == VDisplayProxy::kPopShown) {
                        display->ClosePage(0x0f);
                    }
                    display->ClosePage(0x0e);
                    display->ClosePage(0x0b);
                    bap->SetOpsPopupMode(0);
                    m_err_flag_ac = 1;
                    m_err_flag_ad = 1;
                    m_err_flag_ae = 1;
                }
                if (m_power_state == 2 && dev.acc_status == 0 && prev_acc != 0) {
                    VBTProxy* bt = VBTProxy::Instance();
                    VDisplayProxy* display = VDisplayProxy::Instance();
                    if (bt->IsReminderEnabled() && bt->GetHfpConnectState() != 0 &&
                        display->GetPopPageState(0x2a) != VDisplayProxy::kPopShown) {
                        display->ShowPopPage(0x2a);
                    }
                }
                m_ignition_status = dev.ignition_status;
                m_acc_status = dev.acc_status;
                VBAPProxy::Instance()->RefreshBatteryLowWarning();
                POWER_LOG("RecieveVmfMsg", 0x73d,
                          " ==== HMI ==== INFO: ======VPowerProxy::PA_OUT_DEV_STS m_ucIgnitionStatus=%d "
                          "m_ucACCStatus=%d ",
                          m_ignition_status, m_acc_status);
                if (len >= 2) {
                    const bool row_lowline =
                        VAppConnectProxy::Instance()->GetRegionMode() == 2 && m_platform_type == 2;
                    m_aux_mode = row_lowline ? 0 : static_cast<uint8_t>((data[1] & 0x0c) >> 2);
                    m_sd_slot_status = static_cast<uint8_t>((data[1] & 0x30) >> 4);
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) task->PostVersionMsg(grp, sub, data, len);
            }
        } else if (sub == kPaOutVrmInfo && len >= 3) {
            POWER_LOG("RecieveVmfMsg", 0x836,
                      " ==== HMI ==== INFO: ======VPowerProxy::PA_OUT_VRM_INTO m_platform_type =%d", data[0]);
            // A platform change re-reads the system setup block, whose read
            // reply decides region and language (VPSSProxy 0x001c5a90).
            // TODO(phase3): the 11-byte part number at pData[4] selects the
            // 5JF035187 diag mode.
            if (m_platform_type != data[0]) {
                VPSSProxy::Instance()->OnSendPSSReadSystemSetupStatusRequest();
            }
            m_platform_type = data[0];
            m_platform_sub = data[1];
            m_vrm_info = data[2];
            RecomputeBtCoding();
            if (len >= 15) {
                QMutexLocker lock(&m_version_lock);
                memcpy(m_versions.part, data + 4, 11);
            }
        } else if (sub == 0x0a && len >= 0x59) {
            QMutexLocker lock(&m_version_lock);
            memcpy(m_versions.ap, data, 4);
            memcpy(m_versions.vip, data + 8, 4);
            memcpy(m_versions.bluetooth, data + 0x12, 2);
            memcpy(m_versions.hardware, data + 0x1f, 3);
            memcpy(m_versions.software[0], data + 0x45, 10);
            memcpy(m_versions.software[1], data + 0x4f, 10);
            lock.unlock();
            if (VDisplayTask* task = VDisplayTask::Instance()) task->PostVersionMsg(grp, sub, data, len);
        } else if (sub == 0x11 && len >= 3) {
            VSystemTimeCalendarProxy::Instance()->RestoreDate(data);
        } else if (sub == kPaOutTimeDisplay && len >= 3) {
            // TODO(phase3): turning the clock flag on while the BT page and
            // standby are up shows the clock page (0x0005c560..0x0005c8c0).
            m_time_flags[0] = data[0];
            m_time_flags[1] = data[1];
            m_time_flags[2] = data[2];
        } else if (sub == kPaOutRvcCoded && len >= 2) {
            m_rvc_coded = data[1] == 1;
        } else if (sub == kPaOutDiscStatus && len >= 1) {
            m_disc_status = data[0] != 0 ? 1 : 0;
        } else if (sub == 0x10 && len >= 4 && m_zeroCoding) {
            m_vehicleModel = PqVehicleModel(m_vrm_info);
        } else if (sub == kPaOutBtCoding && len >= 1) {
            // Platform 2 takes the coding byte; platform 1 only with an
            // App-Connect region of 1 or 2; every other platform reads coded.
            m_bt_coding_raw = data[0];
            m_bt_coding_received = true;
            RecomputeBtCoding();
        } else if (sub == 7 && len >= 9) {
            const int16_t tmode = static_cast<int16_t>((static_cast<uint16_t>(data[0]) << 8) | data[1]);
            const int16_t disp = static_cast<int16_t>((static_cast<uint16_t>(data[4]) << 8) | data[5]);
            const int16_t mech = static_cast<int16_t>((static_cast<uint16_t>(data[6]) << 8) | data[7]);
            const uint8_t temp_state = data[8];
            VDisplayProxy* display = VDisplayProxy::Instance();
            const VipTempAction act = EvaluateVipTemperature(
                &m_prev_temp_state, &m_temp_protect, disp, temp_state,
                display->GetPopPageState(0x69) == VDisplayProxy::kPopShown,
                display->GetPopPageState(0x6a) == VDisplayProxy::kPopShown);
            if (act.close_69) display->ClosePage(0x69);
            if (act.close_6a) display->ClosePage(0x6a);
            if (act.close_6d) display->ClosePage(0x6d);
            if (act.show_69) display->ShowPopPage(0x69);
            if (act.show_6a) display->ShowPopPage(0x6a);
            if (act.show_6d) display->ShowPopPage(0x6d);
            if (act.turn_off_backlight) TurnOffBacklightForPopup();
            if (act.restore_backlight_check && CheckBacklightAfterCamera() == 0) {
                RestoreBacklight();
            }
            if (act.reset_media_temp_ui) {
                // TODO(phase3): stock 0x0005bab4 resets the media/CD thermal UI state
                // when entering temperature warning/protection; VMediaProxy does not
                // yet expose that thermal-UI reset hook.
            }
            if (temp_state > 4) {
                POWER_LOG("RecieveVmfMsg", 0x7b7,
                          " ==== HMI ==== INFO: ======VPowerProxy::PA_OUT_VIP_TEMPERATURE --ERROR-- "
                          "eTempState = %d (tmode = %d, disp = %d, mech = %d)",
                          temp_state, tmode, disp, mech);
            }
            m_temp_mode = tmode;
            m_temp_disp = disp;
            m_temp_mech = mech;
        } else if (sub == 8 && len >= 4) {
            {
                QMutexLocker lock(&m_version_lock);
                m_mem_total_mb = static_cast<uint16_t>((static_cast<uint16_t>(data[0]) << 8) | data[1]);
                m_mem_used_mb = static_cast<uint16_t>((static_cast<uint16_t>(data[2]) << 8) | data[3]);
            }
            if (VDisplayTask* task = VDisplayTask::Instance()) {
                task->PostPowerMsg(grp, sub, data, len);
            }
        }
    } else if (grp == kGrpPower0d) {
        if (sub == 0 && len >= 2) {
            m_grp0d_1 = data[0];
            m_grp0d_0 = data[1];
        } else if (sub == 2 && len >= 1) {
            m_grp0d_1 = data[0];
            m_grp0d_0 = data[0];
        }
    } else if (grp == kGrpPower0e) {
        // Forwarded unchanged.
    } else if (grp == kGrpHmiPowerIn) {
        if (sub == 3 && len >= 7 && data[0] == 1)
            VSystemTimeCalendarProxy::Instance()->RestoreDate(data + 4);
        if (sub == kWakeStateNotify && len >= 1) {
            PowerRunFlags flags = {m_startup_state, m_hmi_run, m_running_init};
            const bool was_running = m_startup_state == 2;
            const bool running_cascade = ApplyPowerWakeState(&flags, data[0]);
            m_startup_state = flags.startup_state;
            m_running_init = flags.running_init;
            if (data[0] == kWakeStateIdle) {
                POWER_LOG("RecieveVmfMsg", 0x13d, " ==== HMI ==== INFO: -------VPowerProxy::WS_IDLE 555555555555");
                VDisplayProxy* display = VDisplayProxy::Instance();
                display->ClosePage(0x6b);
                display->ClosePage(0x64);
                VBAPProxy::Instance()->CloseFpaPopup();
                if (was_running) VBAPProxy::Instance()->OnSetBAPHMIShutDown();
                SendWakeStateToPowerAgent(1);
            } else if (data[0] == kWakeStateRunning) {
                // TODO(phase3): the rest of the WS_RUNNING cascade re-reads
                // PSS, media, diag and BT state (0x0005c040..0x0005c0b8).
                if (g_firstNetworkStart) {
                    VBAPProxy::Instance()->OnSendNetworkHMIStartUp();
                    g_firstNetworkStart = false;
                }
                if (running_cascade) {
                    // Re-read the App-Connect coding: diag writes it to PSS
                    // during boot, possibly after the query from main().
                    VAppConnectProxy::Instance()->QueryPssCoding();
                    // Tell the VIP that HMI is running (0x8f:0x27 item 6);
                    // RH850 resets the headunit ~15 s later if this is missed.
                    VAudioProxy::Instance()->OnSendHMIRunningStatusToVIP();
                    VPSSProxy::Instance()->OnSendPSSReadDiagcodingRequest();
                    VPSSProxy::Instance()->OnSendPSSSendMediaSubfolderincRequest();
                    VPSSProxy::Instance()->ReadAdditionalSetupBlocks();
                    // The VIP's 0x81 answer re-runs the start-up handshake
                    // (VControlTask 0x00034630 -> GetPwrCurStateToPowerAgent),
                    // and its RUN reply sets hmi_run again. Without it a
                    // wake-state cycle after the boot page (our hmi starts
                    // faster than stock) left hmi_run 0 and every key dropped.
                    VAudioProxy::Instance()->OnGetAudioModeFromVIP();
                    if (VControlTask* ctrl = VControlTask::Instance()) ctrl->StartAudioRequestTimer(200);
                }
                POWER_LOG("RecieveVmfMsg", 0x1b3, " ==== HMI ==== INFO: -------VPowerProxy::WS_RUNNING 6666666");
                // TODO(phase3): 0x000ebb38 / 0x000ebd1c come first in stock.
                VAMFMProxy::Instance()->OnBandQuery4fOpera();
                // TODO(phase3): 0x0005b8a8 follows in stock.
            }
            m_hmi_run = flags.hmi_run;
            VDisplayProxy::Instance()->UpdateBacklight();
            if (data[0] == kWakeStateRunning) {
                // Stock 0x0005bab4 (lines 1923..1929): refresh power-agent state
                // after WS_RUNNING so platform type, clock flags and ignition are
                // populated before the main page is constructed.
                // DEVIATION: omit onSendGetDiagCodingInfo() (0x0c:0x0d) here — our
                // HMI reaches WS_RUNNING before opt/diag populates pwr_agent's
                // rvc_coding_flag from VIP, which would clobber main()'s stdplus.ini
                // RVC flag to 0; live 0x0c:0x0d broadcasts from diag still apply.
                onSendRequestClockDate();
                onSendGetDateTimeValidStatus();
                onSendGetFlatformType();
                onSendGetVersionInfo();
                onSendGetDeviceStatus();
                onSendGetHostStartStatus();
            }
        } else if (sub == 0xd9) {
            SendHeartbeatToPowerAgent(1, 0);
        } else if (sub == 1 && len >= 5) {
            m_handover_time = static_cast<uint32_t>(data[1]) | (static_cast<uint32_t>(data[2]) << 8) |
                              (static_cast<uint32_t>(data[3]) << 16) | (static_cast<uint32_t>(data[4]) << 24);
        }
        // TODO(phase3): sub 1 (clock), 2, 3, 4 (system time).
    } else if (grp == kGrpVipHmi) {
        if (sub == 1 && len >= 2) {
            uint8_t audio_mode = 0;
            if (DecodeVipAudioMode(data, len, &audio_mode)) {
                m_audio_mode = audio_mode;
                POWER_LOG("RecieveVmfMsg", 0x8c4, " ==== HMI ==== INFO: MSG_VIPHMI_APHMI_AUDIO_MODE =%d", audio_mode);
            } else if (data[0] == 0x83) {
                VDisplayProxy* display = VDisplayProxy::Instance();
                if (display->GetSafeCodeLockState() == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2) {
                    uint8_t key_flag = display->GetSafeCodeAssemblyKeyFlag();
                    uint8_t asm_en = display->GetSafeCodeAssemblyUnlockEnable();
                    uint8_t asm_cnt = display->GetSafeCodeAssemblyUnlockCount();
                    const SafeCodeAssemblyAction act =
                        EvaluateSafeCodeAssemblyUnlock(data[1], &key_flag, &asm_en, &asm_cnt);
                    display->SetSafeCodeAssemblyKeyFlag(key_flag);
                    if (act.sync_pss) {
                        display->SetSafeCodeAssemblyUnlockCount(asm_cnt);
                        display->SetSafeCodeAssemblyUnlockEnable(asm_en);
                        display->SyncSafeCodeAssemblyUnlockToPSS();
                    }
                    if (act.unlock) {
                        display->SetSafeCodeUnlockSrc(2);
                        display->UnlockSafeCode();
                    }
                    return;
                }
                VIPKeyControl(data[1]);
            } else if (data[0] == 0x8c && len >= 3 && (data[1] == 0x15 || data[1] == 0x16)) {
                if (VDisplayProxy::Instance()->GetSafeCodeLockState() == 1 &&
                    VAppConnectProxy::Instance()->GetRegionMode() == 2) {
                    return;
                }
                VControlTask* control = VControlTask::Instance();
                if (control) control->PostVolumeKey(data[1] == 0x15 ? 2 : 3, data[2]);
            } else if (data[0] == 0x82) {
                const bool row_lowline = VAppConnectProxy::Instance()->GetRegionMode() == 2 && m_platform_type == 2;
                m_aux_mode = (!row_lowline && data[1] == 1) ? 1 : 0;
                POWER_LOG("RecieveVmfMsg", 0x8bf, " ==== HMI ==== INFO: MSG_VIPHMI_APHMI_AUX_STATE =%d", data[1]);
            } else if (data[0] == 0x84 && len >= 3) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_brightness_day = data[1];
                    m_brightness_night = data[2];
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x86 && len >= 3) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_standby_timer = static_cast<uint16_t>((static_cast<uint16_t>(data[1]) << 8) | data[2]);
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x87 && len >= 2) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_power_save_timer = data[1];
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x88 && len >= 2) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_power_down_delay_timer = data[1];
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x89 && len >= 5) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_auto_reset_count = static_cast<uint16_t>((static_cast<uint16_t>(data[1]) << 8) | data[2]);
                    m_manual_reset_count = static_cast<uint16_t>((static_cast<uint16_t>(data[3]) << 8) | data[4]);
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x8b && len >= 4) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_hw_info = static_cast<uint16_t>((static_cast<uint16_t>(data[2]) << 8) | data[3]);
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x8e && len >= 2) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_hour_mode_timer = data[1];
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x8f && len >= 2) {
                {
                    QMutexLocker lock(&m_version_lock);
                    m_phone_timer = data[1];
                }
                if (VDisplayTask* task = VDisplayTask::Instance()) {
                    task->PostPowerMsg(grp, sub, data, len);
                }
            } else if (data[0] == 0x90 && m_platform_type == 1 &&
                       VAppConnectProxy::Instance()->GetRegionMode() == 2) {
                if (__sync_lock_test_and_set(&m_ecall_mute, data[1]) != data[1]) {
                    VDisplayProxy* display = VDisplayProxy::Instance();
                    if (data[1] == 1) {
                        display->ForceClosePage(0x49);
                        display->ForceClosePage(0x4a);
                        display->ForceClosePage(0x4b);
                        display->ForceClosePage(0x4c);
                        display->ShowPopPage(0xa4);
                    } else {
                        display->ForceClosePage(0xa4);
                    }
                }
            }
            // TODO(phase3): 0x83 / 0x8c steering-wheel keys, 0x84..0x8f.
        }
    } else {
        return;  // stock: other groups are not forwarded
    }
    m_notify_sink->PowersubsystemNotifyMsg(grp, sub, data, len);
    // TODO(phase3): stock also posts the message to VDisplayTask (0x00063830).
}

// DEVIATION: take one snapshot for the getters at 0x5a2b8, 0x5a2f0, 0x5a30c, 0x5a378 and 0x5a3ac.
VPowerProxy::Versions VPowerProxy::GetVersions() const {
    QMutexLocker lock(&m_version_lock);
    return m_versions;
}

// 0x00059f34 VPowerProxy::onSendGetDateTimeValidStatus
void VPowerProxy::onSendGetDateTimeValidStatus() {
    const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x09, 0x09};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00059f88 VPowerProxy::onSendRequestClockDate
void VPowerProxy::onSendRequestClockDate() {
    const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x11, 0x11};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00059fdc VPowerProxy::onSendGetFlatformType
void VPowerProxy::onSendGetFlatformType() {
    const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x06, 0x06};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005a0c0 VPowerProxy::onSendGetVersionInfo
void VPowerProxy::onSendGetVersionInfo() {
    const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x0a, 0x0a};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005a114 VPowerProxy::onSendGetDiagCodingInfo
void VPowerProxy::onSendGetDiagCodingInfo() {
    const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x0d, 0x0d};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005a168 VPowerProxy::onSendGetDeviceStatus
void VPowerProxy::onSendGetDeviceStatus() {
    const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x04, 0x04};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005a1bc VPowerProxy::onSendGetHostStartStatus
void VPowerProxy::onSendGetHostStartStatus() {
    const uint8_t msg[] = {0x0b, 3, 0, 3, 0x0c, 0x0f, 0x0f};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00056b88 VPowerProxy::onSendBrightnessValueToVIP
void VPowerProxy::onSendBrightnessValueToVIP(uint8_t val) {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x02, 0x09, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00056c34 VPowerProxy::GetBrightnessValues
// Name is ours.
void VPowerProxy::GetBrightnessValues(uint8_t* day, uint8_t* night) const {
    if (!day || !night) return;
    QMutexLocker lock(&m_version_lock);
    *day = m_brightness_day;
    *night = m_brightness_night;
}

// 0x00056c50 VPowerProxy::onSendResetEtmSettingCmd
void VPowerProxy::onSendResetEtmSettingCmd() {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x01, 0x0a};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00057050 VPowerProxy::onSendGetStandbyTimerValue
void VPowerProxy::onSendGetStandbyTimerValue() {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x01, 0x0e};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005723c VPowerProxy::onSendGetPowerSaveTimerValue
void VPowerProxy::onSendGetPowerSaveTimerValue() {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x01, 0x0f};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000572e0 VPowerProxy::onSendGetPowerDownDelayTimerValue
void VPowerProxy::onSendGetPowerDownDelayTimerValue() {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x01, 0x10};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00057384 VPowerProxy::onSendGetHardwareInfo
void VPowerProxy::onSendGetHardwareInfo() {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x01, 0x11};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00059ee0 VPowerProxy::onSendGetMemoryInfo
void VPowerProxy::onSendGetMemoryInfo() {
    const uint8_t msg[] = {0x0b, 0x03, 0x00, 0x03, 0x0c, 0x08, 0x08};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00056cf0 VPowerProxy::onSendSetStandbyTimerValue
void VPowerProxy::onSendSetStandbyTimerValue(uint16_t val) {
    uint8_t msg[7];
    if (EtmBuildPowerTimerSetFrame(1, val, msg) == 7) SendVmfMsg(msg, sizeof(msg));
}

// 0x00056da4 VPowerProxy::onSendSetHourModeTimerValue
void VPowerProxy::onSendSetHourModeTimerValue(uint8_t val) {
    uint8_t msg[7];
    if (EtmBuildPowerTimerSetFrame(2, val, msg) == 6) SendVmfMsg(msg, 6);
}

// 0x00056e50 VPowerProxy::onSendSetPhoneTimerValue
void VPowerProxy::onSendSetPhoneTimerValue(uint8_t val) {
    uint8_t msg[7];
    if (EtmBuildPowerTimerSetFrame(3, val, msg) == 6) SendVmfMsg(msg, 6);
}

// 0x00056efc VPowerProxy::onSendSetPowerSaveTimerValue
void VPowerProxy::onSendSetPowerSaveTimerValue(uint8_t val) {
    uint8_t msg[7];
    if (EtmBuildPowerTimerSetFrame(4, val, msg) == 6) SendVmfMsg(msg, 6);
}

// 0x00056fa8 VPowerProxy::onSendSetPowerDownDelayTimerValue
void VPowerProxy::onSendSetPowerDownDelayTimerValue(uint8_t val) {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x02, 0x0d, val};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000570f4 VPowerProxy::onSendGetHourModeTimerValue
void VPowerProxy::onSendGetHourModeTimerValue() {
    uint8_t msg[5];
    if (EtmBuildPowerTimerGetFrame(2, msg) == 5) SendVmfMsg(msg, sizeof(msg));
}

// 0x00057198 VPowerProxy::onSendGetPhoneTimerValue
void VPowerProxy::onSendGetPhoneTimerValue() {
    uint8_t msg[5];
    if (EtmBuildPowerTimerGetFrame(3, msg) == 5) SendVmfMsg(msg, sizeof(msg));
}

// 0x00057428 VPowerProxy::onSendSetPowerDefaultValue
void VPowerProxy::onSendSetPowerDefaultValue() {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x01, 0x12};
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0005a04c VPowerProxy::GetMemoryInfo
void VPowerProxy::GetMemoryInfo(uint16_t* used, uint16_t* total) const {
    if (!used || !total) return;
    QMutexLocker lock(&m_version_lock);
    *used = m_mem_used_mb;
    *total = m_mem_total_mb;
}

// 0x00057504 VPowerProxy::GetStandbyTimerValue
uint16_t VPowerProxy::GetStandbyTimerValue() const {
    QMutexLocker lock(&m_version_lock);
    return m_standby_timer;
}

// 0x0005750c VPowerProxy::GetPowerSaveTimerValue
uint8_t VPowerProxy::GetPowerSaveTimerValue() const {
    QMutexLocker lock(&m_version_lock);
    return m_power_save_timer;
}

// 0x0005751c VPowerProxy::GetHourModeTimerValue
uint8_t VPowerProxy::GetHourModeTimerValue() const {
    QMutexLocker lock(&m_version_lock);
    return m_hour_mode_timer;
}

// 0x00057524 VPowerProxy::GetPhoneTimerValue
uint8_t VPowerProxy::GetPhoneTimerValue() const {
    QMutexLocker lock(&m_version_lock);
    return m_phone_timer;
}

// 0x0005752c VPowerProxy::GetResetCounts
void VPowerProxy::GetResetCounts(uint16_t* auto_resets, uint16_t* manual_resets) const {
    if (!auto_resets || !manual_resets) return;
    QMutexLocker lock(&m_version_lock);
    *auto_resets = m_auto_reset_count;
    *manual_resets = m_manual_reset_count;
}

// 0x00057548 VPowerProxy::onSendGetBatteryState
void VPowerProxy::onSendGetBatteryState() {
    const uint8_t msg[] = {0x8f, 0x27, 0x00, 0x01, 0x13};
    POWER_LOG("onSendGetBatteryState", 0xea3,
              " ==== HMI ==== INFO: VPowerProxy::onSendGetBatteryState pData[5]=%d", 0x13);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x000575ec VPowerProxy::GetBatteryVoltage
uint16_t VPowerProxy::GetBatteryVoltage() const {
    QMutexLocker lock(&m_version_lock);
    return m_hw_info;
}

// Alias kept for Task 6 compatibility (stock 0x000575ec returns battery voltage at +0x72).
uint16_t VPowerProxy::GetHardwareInfo() const {
    return GetBatteryVoltage();
}
