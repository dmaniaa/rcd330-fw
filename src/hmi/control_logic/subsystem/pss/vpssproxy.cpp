// Stock source: control_logic/subsystem/pss/vpssproxy.cpp
#include "control_logic/subsystem/pss/vpssproxy.h"
#include <string.h>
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
    : m_bt_configured_for_mqb(0), m_logged(false), m_retry(0), m_logged_no_retry_timer(false) {
    ResetSetupReadRetry(&m_setup_retry);
    memset(m_setup_reply, 0, sizeof(m_setup_reply));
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
    uint8_t msg[kSetupWriteBytes];
    QMutexLocker lock(&m_setup_lock);
    if (!BuildPssWriteTouchTone(m_setup_reply, sizeof(m_setup_reply),
                                VDisplayProxy::Instance()->GetTouchTone(), msg)) {
        // DEVIATION: without the other settings, keep the toggle session-local.
        log_simple("INFO", "VPSSProxy: touch tone not saved, no complete setup block");
        return;
    }
    if (!SendVmfMsg(msg, sizeof(msg))) log_simple("ERROR", "VPSSProxy: setup write send failed");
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
// TODO(phase3e): block 0x60 restores the Exlap setting and writes its normalized
// value via 0x001c4204.
// TODO(phase3): the other blocks, the rest of the 0x4b replies (setup
// fields, the setup object 0x001ffc10), and the post to VDisplayTask
// (0x000633a4 -> 0x00064278) every reply ends with.
void VPSSProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (data == 0) {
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
    if (grp == kGroups[0] && sub == 0xca && len >= 2 && data[0] == kPssBlkSystemSetupNew) {
        if (data[1]) log_simple("ERROR", "VPSSProxy: setup write failed, status %u", data[1]);
        return;
    }
    if (grp == kGroups[0] && sub == kPssReadReplySub && len && data[0] == kPssBlkSystemSetupNew) {
        const bool complete = IsCompleteSetupReply(data, len);
        {
            QMutexLocker lock(&m_setup_lock);
            m_setup_reply[0] = 0;
            if (complete) {
                memcpy(m_setup_reply, data, sizeof(m_setup_reply));
                VDisplayProxy::Instance()->RestoreTouchTone(data[kTouchToneIndex] != 0);
            }
        }
        if (len < 2) return;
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
            VDisplayProxy::Instance()->RestoreTouchTone(true);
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
