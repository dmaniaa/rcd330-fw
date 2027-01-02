// Stock source: control_logic/subsystem/pss/vpssproxy.cpp
#include "control_logic/subsystem/pss/vpssproxy.h"
#include <string.h>
#include <QtCore/QTime>
#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "display/vdisplaytask.h"
#include "control_logic/subsystem/bt/vbtproxy.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/pss/vpssretrytimer.h"
#include "service/osal/osal_api.h"

namespace {

// 0x0096a2cc kGroups
const uint8_t kGroups[1] = {0x72};

VPSSProxy* g_pSSProxy = 0;

const char kFile[] = "control_logic/subsystem/pss/vpssproxy.cpp";

#define PSS_LOG(func, line, ...)                         \
    do {                                                 \
        log_simple("INFO", __VA_ARGS__);                 \
        printlog(3, "INFO", kFile, func, line, __VA_ARGS__); \
    } while (0)

} // namespace

// TODO(phase3): stock member state.
// 0x001c3338 VPSSProxy::VPSSProxy
VPSSProxy::VPSSProxy()
    : m_bt_configured_for_mqb(0),
      m_logged(false),
      m_retry(0),
      m_logged_no_retry_timer(false),
      m_exlap(true),
      m_aa_opt1(1),
      m_aa_opt2(1),
      m_aa_drive_level(0) {
    memset(m_speller, 0, sizeof(m_speller));
    ResetSetupReadRetry(&m_setup_retry);
    memset(m_setup_reply, 0, sizeof(m_setup_reply));
    m_setup_reply[kSetupBrightness] = 2;
    m_setup_reply[kSetupKeyboard] = m_setup_reply[kSetupClock] = m_setup_reply[kSetupTouchTone] = m_setup_reply[kSetupRegion] = 1;
}

// 0x001c338c VPSSProxy::Instance
VPSSProxy* VPSSProxy::Instance() {
    if (g_pSSProxy == 0) {
        g_pSSProxy = new VPSSProxy();
    }
    return g_pSSProxy;
}

// 0x001c33d4 VPSSProxy::Init
void VPSSProxy::Init() {
    RegisterVmfGroup(kGroups, sizeof(kGroups));
}

// Ours; see the header.
void VPSSProxy::SetSetupReadRetryThread(QThread* thread) {
    if (thread == 0 || m_retry != 0) {
        return;
    }
    m_retry = new VPssRetryTimer(kSetupReadRetryMs);
    m_retry->moveToThread(thread);
}

// 0x001c3ce0 VPSSProxy::OnSendPSSReadSystemSetupStatusRequest
void VPSSProxy::OnSendPSSReadSystemSetupStatusRequest() {
    // DEVIATION: a fresh request restarts the status-10 retry budget. Its
    // only caller (PA_OUT_VRM_INTO) runs on the VMF thread, like the replies.
    ResetSetupReadRetry(&m_setup_retry);
    {
        QMutexLocker lock(&m_setup_lock);
        m_setup_reply[0] = 0;
    }
    SendSystemSetupReadMsg();
}

// 0x001c3b18 VPSSProxy::OnSendPSSWriteSystemSetupStatusRequest
void VPSSProxy::OnSendPSSWriteSystemSetupStatusRequest() {
    SetSetupField(kSetupTouchTone, VDisplayProxy::Instance()->GetTouchTone());
}

uint8_t VPSSProxy::GetSetupField(SetupField field) const {
    QMutexLocker lock(&m_setup_lock);
    return ValidSetupField(field, 0) ? m_setup_reply[field] : 0;
}

void VPSSProxy::SetSetupField(SetupField field, uint8_t value) {
    QMutexLocker lock(&m_setup_lock);
    uint8_t msg[kSetupWriteBytes];
    // DEVIATION: without a complete read, retain edits locally to protect unknown fields.
    if (!ValidSetupField(field, value)) return;
    // 0x1c3b18 serializes the live display flag, not the value from the last boot.
    m_setup_reply[7] = VDisplayProxy::Instance()->ScreenOffEnabled();
    const bool ready = BuildPssSetupWrite(m_setup_reply, sizeof(m_setup_reply), field, value, msg);
    if (field == kSetupBrightness) SendScreenSetting(7, value);
    m_setup_reply[field] = value;
    if (ready && !SendVmfMsg(msg, sizeof(msg))) log_simple("ERROR", "VPSSProxy: setup write send failed");
    if (field == kSetupClock) SendScreenSetting(0x14, value);
}

// Shared wire layout from 0x00056adc and 0x00050870.
void VPSSProxy::SendScreenSetting(uint8_t item, uint8_t value) {
    const uint8_t msg[] = {0x8f, 0x27, 0, 2, item, value};
    if (!SendVmfMsg(msg, sizeof(msg))) log_simple("ERROR", "VPSSProxy: VIP screen setting send failed");
}

// 0x001c42e8 VPSSProxy::OnSendPSSReadSystemExlapServerRequest
void VPSSProxy::OnSendPSSReadSystemExlapServerRequest() {
    const uint8_t msg[] = {0x8c, 0, 0, 6, 0x72, 0x60, 0, 0, 0, 1};
    if (!SendVmfMsg(msg, sizeof(msg))) log_simple("ERROR", "Exlap read failed");
}

// DEVIATION: group the power-up reads here (name 0x001c3700, speller 0x001c498c,
// SafeCode 0x001c4aa4 / 0x001c4b5c / 0x001c4cb4 / 0x001c4e18).
void VPSSProxy::ReadAdditionalSetupBlocks() {
    const uint8_t name[] = {0x8c, 0, 0, 6, 0x72, 0x0b, 0, 0, 0, 40};
    const uint8_t speller[] = {0x8c, 0, 0, 6, 0x72, 0x56, 0, 0, 0, 3};
    const uint8_t sc_pw[] = {0x8c, 0, 0, 6, 0x72, 0x58, 0, 0, 0, 5};
    const uint8_t sc_rem[] = {0x8c, 0, 0, 6, 0x72, 0x59, 0, 0, 0, 1};
    const uint8_t sc_lock[] = {0x8c, 0, 0, 6, 0x72, 0x5a, 0, 0, 0, 1};
    const uint8_t sc_asm[] = {0x8c, 0, 0, 6, 0x72, 0x5c, 0, 0, 0, 2};
    SendVmfMsg(name, sizeof(name));
    OnSendPSSReadSystemExlapServerRequest();
    SendVmfMsg(speller, sizeof(speller));
    SendVmfMsg(sc_pw, sizeof(sc_pw));
    SendVmfMsg(sc_rem, sizeof(sc_rem));
    SendVmfMsg(sc_lock, sizeof(sc_lock));
    SendVmfMsg(sc_asm, sizeof(sc_asm));
}

// 0x001c360c VPSSProxy::OnSendPSSWriteBTFriendlyNameRequest
void VPSSProxy::OnSendPSSWriteBTFriendlyNameRequest(const uint8_t* name, unsigned length) {
    if (!name || length > 40) return;
    uint8_t msg[sizeof(kFactoryBtName)];
    memcpy(msg, kFactoryBtName, sizeof(msg));
    memcpy(msg + 11, name, length);
    if (!SendVmfMsg(msg, sizeof(msg))) log_simple("ERROR", "VPSSProxy: BT name write failed");
}

bool VPSSProxy::GetSpellerLanguage(unsigned index) const {
    QMutexLocker lock(&m_setup_lock);
    return index < 3 && m_speller[index];
}

// 0x0005076c VDisplayProxy::SetSpellerLanguage
// DEVIATION: keep the three flags beside the PSS writer.
void VPSSProxy::SetSpellerLanguage(unsigned index, bool enabled) {
    if (index >= 3) return;
    QMutexLocker lock(&m_setup_lock);
    m_speller[index] = enabled;
    WriteSpellerLocked();
}

void VPSSProxy::WriteSpellerLocked() {
    uint8_t msg[14] = {0x8c, 1, 0, 10, 0x72, 0x56, 0, 0, 0, 0, 3};
    memcpy(msg + 11, m_speller, 3);
    if (!SendVmfMsg(msg, sizeof(msg))) log_simple("ERROR", "VPSSProxy: speller write send failed");
}

// 0x001c5414 VPSSProxy::GetExlap
bool VPSSProxy::GetExlap() const {
    QMutexLocker lock(&m_setup_lock);
    return m_exlap;
}

// 0x003abac8 VPSSProxy::RequestExlap
// DEVIATION: share the enable and disable (0x003abb04) senders here, and apply
// the SafeCode lock gate from VExlapProxy (0x003abb40:40).
void VPSSProxy::RequestExlap(bool enabled) {
    if (enabled && VDisplayProxy::Instance()->GetSafeCodeLockState() == 1 &&
        VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return;
    }
    // Stock 0x003abac8 enables the server and 0x003abb04 disables it.
    const uint8_t cmd[] = {0xc4, static_cast<uint8_t>(enabled ? 4 : 5), 0, 0};
    if (!SendVmfMsg(cmd, sizeof(cmd))) log_simple("ERROR", "Exlap server command send failed");
}

// 0x001c4c00 VPSSProxy::OnSendPSSWriteSystemSafecodeLockStateRequest
void VPSSProxy::OnSendPSSWriteSystemSafecodeLockStateRequest(uint8_t locked) {
    const uint8_t msg[12] = {0x8c, 1, 0, 8, 0x72, 0x5a, 0, 0, 0, 0, 1, locked};
    PSS_LOG("OnSendPSSWriteSystemSafecodeLockStateRequest", 0x8e5,
            " ==== HMI ==== INFO: VPSSProxy::OnSendPSSWriteSystemSafecodeLockStateRequest %d %d", 12, locked);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00051b8c VPSSProxy::OnSendPSSWriteSystemSafecodeRemainingAttemptRequest
void VPSSProxy::OnSendPSSWriteSystemSafecodeRemainingAttemptRequest(uint8_t attempts) {
    uint8_t msg[12];
    BuildSafeCodeRemainingAttemptWrite(attempts, msg);
    PSS_LOG("OnSendPSSWriteSystemSafecodeRemainingAttemptRequest", 0x91f,
            " ==== HMI ==== INFO: VPSSProxy::OnSendPSSWriteSystemSafecodeRemainingAttemptRequest %d %d", 12, attempts);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x001c4ed0 VPSSProxy::OnSendPSSWriteSystemSafecodeAssemblyUnlockRequest
void VPSSProxy::OnSendPSSWriteSystemSafecodeAssemblyUnlockRequest(uint8_t enable, uint8_t count) {
    uint8_t msg[13];
    BuildSafeCodeAssemblyUnlockWrite(enable, count, msg);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x001c4204 VPSSProxy::OnSendPSSWriteSystemExlapServerRequest
void VPSSProxy::OnSendPSSWriteSystemExlapServerRequest(bool enabled) {
    QMutexLocker lock(&m_setup_lock);
    m_exlap = enabled;
    const uint8_t msg[] = {0x8c, 1, 0, 8, 0x72, 0x60, 0, 0, 0, 0, 1, static_cast<uint8_t>(enabled)};
    if (!SendVmfMsg(msg, sizeof(msg))) log_simple("ERROR", "VPSSProxy: Exlap write send failed");
}

// 0x000548dc VDisplayProxy::DisplayFactoryReset
// DEVIATION: the PSS proxy owns the setup bytes. Only the running HMI can confirm this reset.
void VPSSProxy::ResetScreenSettings() {
    VPowerProxy* power = VPowerProxy::Instance();
    VDisplayProxy* display = VDisplayProxy::Instance();
    const int mode = VAppConnectProxy::Instance()->GetRegionMode();
    const uint8_t enable[] = {0xc4, 4, 0, 0};
    if (!SendVmfMsg(enable, sizeof(enable))) log_simple("ERROR", "Exlap server reset send failed");
    SetSetupField(kSetupClock, 1);
    display->ApplyRegion(SetupNewBlkFailedRegion(mode, power->GetPlatformType()));
    if (mode == 2) {
        QMutexLocker lock(&m_setup_lock);
        memset(m_speller, 0, sizeof(m_speller));
        WriteSpellerLocked();
    }
    SetSetupField(kSetupKeyboard, 1);
    SetSetupField(kSetupBrightness, 2);
    display->UpdateBacklight();
    if (power->GetHmiRunFlag() == 1) power->RestoreBacklight();
    if (VDisplayTask* task = VDisplayTask::Instance()) task->PostLanguageMsg(display->GetLanguage());
}

bool VPSSProxy::FactoryResetAvailableNow(int row) const {
    VBTProxy* bt = VBTProxy::Instance();
    VAppConnectProxy* app = VAppConnectProxy::Instance();
    return FactoryResetAvailable(row, bt->IsPhoneFunctionAvailable(), bt->GetCallNum() != 0,
                                 !app->GetRegionMode() || app->IsCoded(), app->IsAppDeviceConnected());
}

// 0x00348d20 VAppConnectProxy::ClearSystemAppConnectionPlist
bool VPSSProxy::ClearAppPreferences() {
    return SendVmfMsg(kFactoryPreferList, sizeof(kFactoryPreferList)) &&
           SendVmfMsg(kFactoryCmList, sizeof(kFactoryCmList));
}

// 0x001c59d0 VPSSProxy::OnSendPSSWriteVehicleID
bool VPSSProxy::WriteVehicleId() {
    // STOCK-QUIRK: 0x001c55cc uses 'v' twice and omits 'c'.
    static const char alphabet[] = "0123456789abvdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    uint8_t cmd[75] = {0x8c, 1, 0, 71, 0x72, 0x62, 0, 0, 0, 0, 64};
    const QTime now = QTime::currentTime();
    qsrand(now.second() * 1000 + now.msec());
    for (unsigned i = 11; i < sizeof(cmd); ++i) cmd[i] = alphabet[qrand() % (sizeof(alphabet) - 1)];
    return SendVmfMsg(cmd, sizeof(cmd));
}

// 0x00031764 VControlTask::FactroyResetAll
// DEVIATION: share the disconnected reset paths with the individual cases in
// 0x001c796c. Only synchronous failures from direct sends stop this sequence.
bool VPSSProxy::ResetFactoryCategory(int row) {
    if (!FactoryResetAvailableNow(row)) return false;
    const bool all = row == 1;
    // DEVIATION: stop before issuing irreversible service commands if the
    // selected reset cannot preserve the other fields in block 0x4b.
    if (all || row >= 5) {
        QMutexLocker lock(&m_setup_lock);
        if (!IsCompleteSetupReply(m_setup_reply, sizeof(m_setup_reply))) return false;
    }
    const uint8_t enable[] = {0xc4, 4, 0, 0};
    if (all || row == 3) VAMFMProxy::Instance()->OnFactroyResetOpera();
    if ((all || row == 4) && !SendVmfMsg(kFactoryMedia, sizeof(kFactoryMedia))) return false;
    if (all || row == 5) {
        if (!SendVmfMsg(kFactorySound, sizeof(kFactorySound))) return false;
        VDisplayProxy::Instance()->SetTouchTone(true);
    }
    if (all || row == 6) ResetScreenSettings();
    if (all || row == 7) {
        // Reset all clears both names before the phone command. Phone alone reverses this order.
        if (!all) {
            if (!SendVmfMsg(kFactoryPhone, sizeof(kFactoryPhone))) return false;
            SetSetupField(kSetupPhoneFlag, 1);
        }
        if (!SendVmfMsg(kFactoryBtName, sizeof(kFactoryBtName)) ||
            !SendVmfMsg(kFactoryRadioName, sizeof(kFactoryRadioName))) return false;
        if (all) {
            if (!SendVmfMsg(kFactoryPhone, sizeof(kFactoryPhone))) return false;
            SetSetupField(kSetupPhoneFlag, 1);
            if (!SendVmfMsg(enable, sizeof(enable)) || !ClearAppPreferences()) return false;
        }
    }
    if (all || row == 8) {
        if (all && VAppConnectProxy::Instance()->GetRegionMode() == 2) {
            const uint8_t options[] = {0x8c, 1, 0, 10, 0x72, 0x61, 0, 0, 0, 0, 3, 1, 1, 0};
            if (!SendVmfMsg(options, sizeof(options))) return false;
        }
        // Stock 0x00050b90 stores 1. The writer's getter 0x00050bc0 inverts it.
        SetSetupField(kSetupAppFlag, 0);
        if (!ClearAppPreferences()) return false;
        if (all) return WriteVehicleId();
        return SendVmfMsg(enable, sizeof(enable));
    }
    return true;
}

// 0x001c5258 VPSSProxy::OnSendPSSWriteSystemMMILanguageListRequest
void VPSSProxy::OnSendPSSWriteSystemMMILanguageListRequest(const uint8_t* list, uint8_t len) {
    if (!list) return;
    if (len > 5) len = 5;
    uint8_t msg[16] = {0x8c, 0x01, 0x00, 0x0c, 0x72, 0x5d, 0x00, 0x00, 0x00, 0x00, 0x05};
    memcpy(msg + 11, list, len);
    SendVmfMsg(msg, sizeof(msg));
    log_simple("INFO", " ==== HMI ==== INFO: VPSSProxy::OnSendPSSWriteSystemMMILanguageListRequest %d %d %d %d %d %d",
               16, msg[11], msg[12], msg[13], msg[14], msg[15]);
    printlog(3, "INFO", "control_logic/subsystem/pss/vpssproxy.cpp",
             "OnSendPSSWriteSystemMMILanguageListRequest", 0x9f4,
             " ==== HMI ==== INFO: VPSSProxy::OnSendPSSWriteSystemMMILanguageListRequest %d %d %d %d %d %d",
             16, msg[11], msg[12], msg[13], msg[14], msg[15]);
}

// 0x001c35a4 VPSSProxy::OnSendPSSReadDiagcodingRequest
void VPSSProxy::OnSendPSSReadDiagcodingRequest() {
    static const uint8_t request[] = {0x8c, 0, 0, 6, 0x72, 0x50, 0, 0, 0, 0x19};
    SendVmfMsg(request, sizeof(request));
}

// Combines the two flags derived from the same byte by 0x001c5a90 and
// 0x000c8954. The VMF receiver publishes the result to the display thread.
bool VPSSProxy::IsBtConfiguredForMqb() const {
    return __sync_fetch_and_add(&m_bt_configured_for_mqb, 0) != 0;
}

// 0x001c412c VPSSProxy::OnSendPSSSendMediaSubfolderincRequest
void VPSSProxy::OnSendPSSSendMediaSubfolderincRequest() {
    PSS_LOG("OnSendPSSSendMediaSubfolderincRequest", 0x6de,
            " ==== HMI ==== INFO: [142750]VPSSProxy::OnSendPSSSendMediaSubfolderincRequest %d %d", 10, 0);
    SendVmfMsg(kPssReadMediaSubfolderMsg, sizeof(kPssReadMediaSubfolderMsg));
}

// Ours; see the header.
void VPSSProxy::ResendSystemSetupStatusRequest() {
    SendSystemSetupReadMsg();
}

// Stock 0x001c4048 (no decompile export).
void VPSSProxy::OnSendPSSWriteMediaSubfolderincRequest(uint8_t value) {
    uint8_t msg[12];
    BuildPssWriteMediaSubfolderincMsg(value, msg);
    PSS_LOG("OnSendPSSWriteMediaSubfolderincRequest", 0x6bf,
            " ==== HMI ==== INFO: VPSSProxy::OnSendPSSWriteMediaSubfolderincRequest %d %d", 12, value);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x001c54c0 VPSSProxy::OnSendPSSWriteETMAAOption
void VPSSProxy::OnSendPSSWriteETMAAOption(uint8_t opt1, uint8_t opt2, uint8_t drive_level) {
    {
        QMutexLocker lock(&m_setup_lock);
        m_aa_opt1 = opt1;
        m_aa_opt2 = opt2;
        m_aa_drive_level = drive_level;
    }
    uint8_t msg[14];
    if (EtmBuildAaOptionFrame(opt1, opt2, drive_level, msg) == 14) {
        PSS_LOG("OnSendPSSWriteETMAAOption", 0xa60,
                " ==== HMI ==== INFO: VPSSProxy::OnSendPSSWriteETMAAOption %d %d", 14, opt1);
        SendVmfMsg(msg, sizeof(msg));
    }
}

void VPSSProxy::GetEtmAaOptions(uint8_t* opt1, uint8_t* opt2, uint8_t* drive_level) const {
    QMutexLocker lock(&m_setup_lock);
    if (opt1) *opt1 = m_aa_opt1;
    if (opt2) *opt2 = m_aa_opt2;
    if (drive_level) *drive_level = m_aa_drive_level;
}

// No origin tag: the stock body of 0x001c3ce0, shared by the fresh request
// and the re-send.
void VPSSProxy::SendSystemSetupReadMsg() {
    PSS_LOG("OnSendPSSReadSystemSetupStatusRequest", 0x631,
            " ==== HMI ==== INFO: VPSSProxy::OnSendPSSReadSystemSetupStatusRequest");
    SendVmfMsg(kPssReadSystemSetupMsg, sizeof(kPssReadSystemSetupMsg));
}

// 0x001c5a90 VPSSProxy::RecieveVmfMsg
// The system setup block (0x4b) restores touch tone, region and language.
// STOCK-QUIRK: when the read fails (e.g. unseeded QEMU),
// the region follows the App-Connect coding as decoded at that moment, so
// stock and ours land on en_US or zh_CN depending on whether diag's coding
// reached PSS first.
void VPSSProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (!data || len < 2 || grp != kGroups[0]) return;
    HandleReply(grp, sub, data, len);
    if (VDisplayTask* task = VDisplayTask::Instance()) task->PostPssSubsystemMsg(grp, sub, data, len);
}

void VPSSProxy::HandleReply(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (sub == kPssReadReplySub && data[0] == 0x0b) {
        const PssReadOutcome status = ClassifyPssReadStatus(data[1]);
        if (status == kPssReadIgnored) return;
        std::string name;
        if (status == kPssReadOk) {
            if (len != 47 || data[3] || data[4] || data[5] || data[6] != 40) return;
            name.assign(reinterpret_cast<const char*>(data + 7), strnlen(reinterpret_cast<const char*>(data + 7), 40));
        }
        if (name.empty()) {
            name = BtDefaultRadioName(VDisplayProxy::Instance()->GetLanguage(), VPowerProxy::Instance()->GetPlatformSub());
            OnSendPSSWriteBTFriendlyNameRequest(reinterpret_cast<const uint8_t*>(name.data()), name.size());
        }
        uint8_t payload[41] = {static_cast<uint8_t>(name.size())};
        memcpy(payload + 1, name.data(), name.size());
        VBTProxy::Instance()->SendCommand(BtMakeCommand(0x3e, payload, name.size() + 1));
        return;
    }
    if (sub == kPssReadReplySub && data[0] == 0x56) {
        if (len == 10 && !data[1] && !data[3] && !data[4] && !data[5] && data[6] == 3 &&
            VAppConnectProxy::Instance()->GetRegionMode() == 2) {
            // STOCK-QUIRK: restore invokes the writer once per flag.
            for (unsigned i = 0; i < 3; ++i) SetSpellerLanguage(i, data[7 + i] != 0);
        }
        return;
    }
    if (sub == kPssReadReplySub && data[0] == 0x58) {
        char pin[5] = {};
        if (DecodeSafeCodePasswordPss(data, len, pin)) {
            VDisplayProxy::Instance()->SetSystemSafecode(QString::fromAscii(pin));
        }
        return;
    }
    if (sub == kPssReadReplySub && data[0] == 0x59) {
        VDisplayProxy* display = VDisplayProxy::Instance();
        if (data[1] == 0 && len >= 8) {
            if (display->GetSafeCodeRemainingAttempt() == 0xff) {
                display->SetSafeCodeRemainingAttempt(data[7] < 3 ? data[7] : 2);
            }
        } else if (display->GetSafeCodeRemainingAttempt() == 0xff) {
            display->SetSafeCodeRemainingAttempt(2);
        }
        return;
    }
    if (sub == kPssReadReplySub && data[0] == 0x5a) {
        if (data[1] == 0 && len >= 8) {
            VDisplayProxy* display = VDisplayProxy::Instance();
            if (display->GetSafeCodeLockState() == 0xff) {
                display->SetSafeCodeLockState(data[7]);
            }
        }
        return;
    }
    if (sub == kPssReadReplySub && data[0] == 0x5c) {
        VDisplayProxy* display = VDisplayProxy::Instance();
        if (data[1] == 0 && len >= 9) {
            if (display->GetSafeCodeAssemblyUnlockEnable() == 0xff) {
                display->SetSafeCodeAssemblyUnlockEnable(data[7]);
            }
            if (display->GetSafeCodeAssemblyUnlockCount() == 0xff && data[8] < 0x33) {
                display->SetSafeCodeAssemblyUnlockCount(data[8]);
            }
        } else {
            if (display->GetSafeCodeAssemblyUnlockEnable() == 0xff) {
                display->SetSafeCodeAssemblyUnlockEnable(2);
            }
            if (display->GetSafeCodeAssemblyUnlockCount() == 0xff) {
                display->SetSafeCodeAssemblyUnlockCount(0x32);
            }
            display->SyncSafeCodeAssemblyUnlockToPSS();
        }
        return;
    }
    if (sub == kPssReadReplySub && data[0] == 0x60) {
        bool enabled;
        if (VDisplayProxy::Instance()->GetSafeCodeLockState() == 1 &&
            VAppConnectProxy::Instance()->GetRegionMode() == 2) {
            return;
        }
        if (DecodeExlapReply(data, len, &enabled)) {
            RequestExlap(enabled);
            OnSendPSSWriteSystemExlapServerRequest(enabled);
        }
        return;
    }
    if (grp == kGroups[0] && sub == kPssReadReplySub && len >= 2 && data[0] == 0x50) {
        if (data[1] == 0 && len > 0x17) {
            __sync_lock_test_and_set(&m_bt_configured_for_mqb, (data[0x17] & 0x0b) == 0x0b);
            VBTProxy::Instance()->SetBtCoding(data[0x17]);
            VPowerProxy::Instance()->SetVehicleCoding(data[0x0d]);
        } else if (data[1] < 10 && ((1u << data[1]) & 0x3ec) != 0) {
            __sync_lock_test_and_set(&m_bt_configured_for_mqb, 0);
            VPowerProxy::Instance()->SetVehicleCoding(0);
        }
        return;
    }
    if (grp == kGroups[0] && sub == kPssReadReplySub && len >= 2 && data[0] == 0x4f) {
        if (data[1] == 0 && len >= 8) VMediaProxy::Instance()->SetSubfolderScope(data[7]);
        return;
    }
    if (grp == kGroups[0] && sub == kPssReadReplySub && len >= 2 && data[0] == 0x61) {
        if (data[1] == 0 && len >= 10) {
            QMutexLocker lock(&m_setup_lock);
            m_aa_opt1 = data[7] != 0 ? 1 : 0;
            m_aa_opt2 = data[8] != 0 ? 1 : 0;
            m_aa_drive_level = data[9];
        }
        return;
    }
    if (grp == kGroups[0] && sub == 0xca && len >= 2 && data[0] == kPssBlkSystemSetupNew) {
        if (FailedSetupWrite(sub, data, len)) log_simple("ERROR", "VPSSProxy: setup write failed, status %u", data[1]);
        return;
    }
    if (grp == kGroups[0] && sub == kPssReadReplySub && len && data[0] == kPssBlkSystemSetupNew) {
        const bool complete = IsCompleteSetupReply(data, len);
        {
            QMutexLocker lock(&m_setup_lock);
            if (complete) {
                memcpy(m_setup_reply, data, sizeof(m_setup_reply));
                m_setup_reply[kSetupActive] = data[kSetupActive] != 0;
                m_setup_reply[kSetupKeyboard] = data[kSetupKeyboard] != 0;
                m_setup_reply[kSetupClock] = data[kSetupClock] != 0;
                m_setup_reply[kSetupTouchTone] = data[kSetupTouchTone] != 0;
                SendScreenSetting(7, data[kSetupBrightness]);
                VDisplayProxy::Instance()->RestoreTouchTone(data[kTouchToneIndex] != 0);
                SendScreenSetting(0x14, m_setup_reply[kSetupClock]);
            }
        }
        if (data[1] == 0 && !complete) return;
        // Any other status ends a retry episode (OnSetupReadReply resets).
        const SetupReadRetryStep step = OnSetupReadReply(&m_setup_retry, data[1]);
        if (data[1] == kPssStatusNotReady) {
            // DEVIATION: pss is not loaded yet (status 10, see
            // kPssStatusNotReady); stock ignores this reply because it asks
            // later. Re-send off the VMF thread, bounded per fresh request.
            if (m_retry == 0) {
                if (!m_logged_no_retry_timer) {
                    m_logged_no_retry_timer = true;
                    log_simple("INFO", " ==== HMI ==== INFO: VPSSProxy: setup block 0x4b not ready (status %d), "
                               "no retry timer", data[1]);
                }
            } else if (step == kSetupReadRetryFirst || step == kSetupReadRetry) {
                if (step == kSetupReadRetryFirst) {
                    log_simple("INFO", " ==== HMI ==== INFO: VPSSProxy: setup block 0x4b not ready (status %d), "
                               "retrying every %d ms (max %d)", data[1], kSetupReadRetryMs, kSetupReadMaxRetries);
                }
                m_retry->Schedule();
            } else if (step == kSetupReadGiveUp) {
                log_simple("INFO", " ==== HMI ==== INFO: VPSSProxy: setup block 0x4b still not ready after %d "
                           "retries, giving up", m_setup_retry.retries);
            }
            return;
        }
        const PssReadOutcome outcome = ClassifyPssReadStatus(data[1]);
        if (complete) {
            VDisplayProxy::Instance()->SetRegion(data[0xb]);
        } else if (outcome == kPssReadFailed) {
            {
                QMutexLocker lock(&m_setup_lock);
                m_setup_reply[0] = 0;
                m_setup_reply[kSetupBrightness] = 2;
                m_setup_reply[kSetupKeyboard] = m_setup_reply[kSetupTouchTone] = m_setup_reply[kSetupClock] = 1;
            }
            SendScreenSetting(7, 2);
            VDisplayProxy::Instance()->RestoreTouchTone(true);
            SendScreenSetting(0x14, 1);
            PSS_LOG("RecieveVmfMsg", 0x115,
                    " ==== HMI ==== INFO: VPSSProxy::HMI_SYSTEM_SETUP_PSS_NEWBLK: PSS_STATUS_READ_FAILED ");
            const uint8_t region = SetupNewBlkFailedRegion(VAppConnectProxy::Instance()->GetRegionMode(),
                                                           VPowerProxy::Instance()->GetPlatformType());
            VDisplayProxy::Instance()->ApplyRegion(region);
        }
        return;
    }
    ProxyLogUnhandledOnce(&m_logged, "VPSSProxy", grp, sub);
}
