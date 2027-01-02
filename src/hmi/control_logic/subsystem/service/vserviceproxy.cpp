// Stock source: control_logic/subsystem/service/vserviceproxy.cpp
#include "control_logic/subsystem/service/vserviceproxy.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/page/base/pagemanager.h"
#include "display/page/service/vservice_data.h"
#include "display/vdisplaytask.h"
#include "service/osal/osal_api.h"

namespace {

// 0x0096c798 kServiceProxyGroups
const uint8_t kServiceProxyGroups[3] = {0xbe, 0x6f, 0x80};

VServiceProxy* g_serviceProxy = 0;  // 0x00a0d41c

// Copies src contents appended to dst, then truncates src (safe replacement
// for stock system("cat src >> dst") / system(" > src")).
void AppendAndTruncateFile(const char* src_path, const char* dst_path) {
    FILE* src = fopen(src_path, "rb");
    if (!src) return;
    FILE* dst = fopen(dst_path, "ab");
    if (!dst) {
        fclose(src);
        return;
    }
    char buf[4096];
    size_t n = 0;
    bool write_ok = true;
    while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
        if (fwrite(buf, 1, n, dst) != n) {
            write_ok = false;
            break;
        }
    }
    if (ferror(src)) write_ok = false;
    if (fclose(dst) != 0) write_ok = false;
    fclose(src);
    if (write_ok) {
        FILE* trunc = fopen(src_path, "wb");
        if (trunc) fclose(trunc);
    }
}

} // namespace

// 0x0020164c VServiceProxy::VServiceProxy
VServiceProxy::VServiceProxy()
    : m_screen_shot_flag(false),
      m_systeminfo_update_btn_send(false) {
    memset(m_optlog, 0, sizeof(m_optlog));
}

VServiceProxy::~VServiceProxy() {
    if (g_serviceProxy == this) g_serviceProxy = 0;
}

// 0x00201694 VServiceProxy::Instance
VServiceProxy* VServiceProxy::Instance() {
    if (g_serviceProxy == 0) {
        g_serviceProxy = new VServiceProxy();
    }
    return g_serviceProxy;
}

// 0x002016e0 VServiceProxy::Init
void VServiceProxy::Init() {
    RegisterVmfGroup(kServiceProxyGroups, sizeof(kServiceProxyGroups));
}

// DEVIATION: VBaseProxy has no group unregistration; reset runtime flags only.
void VServiceProxy::Uninit() {
    QMutexLocker lock(&m_lock);
    m_screen_shot_flag = false;
    m_systeminfo_update_btn_send = false;
}

// 0x002016f4 VServiceProxy::SendSWDownloadMode
void VServiceProxy::SendSWDownloadMode(uint8_t mode) {
    uint8_t msg[5];
    BuildServiceSWDownloadModeMsg(mode, msg);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00201744 VServiceProxy::SendSystemUpdateEntry
// Sends VMF 0xBD:0x06 (verified in both opt/hmi 0x00201744 and opt/sysupdate 0x00018358).
void VServiceProxy::SendSystemUpdateEntry(uint8_t mode) {
    uint8_t msg[5];
    BuildServiceSystemUpdateEntryMsg(mode, msg);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00201794 VServiceProxy::SendReleasePackage
void VServiceProxy::SendReleasePackage(uint8_t idx) {
    uint8_t msg[5];
    BuildServiceReleasePackageMsg(idx, msg);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x002017e4 VServiceProxy::SendUpdateStart
void VServiceProxy::SendUpdateStart() {
    uint8_t msg[4];
    BuildServiceUpdateStartMsg(msg);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x00201828 VServiceProxy::SendUpdateExit
void VServiceProxy::SendUpdateExit() {
    uint8_t msg[4];
    BuildServiceUpdateExitMsg(msg);
    SendVmfMsg(msg, sizeof(msg));
}

// 0x0020186c VServiceProxy::SendRadioMonitorType
void VServiceProxy::SendRadioMonitorType(uint8_t type) {
    uint8_t msg[6];
    BuildServiceRadioMonitorTypeMsg(type, msg);
    SendVmfMsg(msg, sizeof(msg));
    VServiceData::Instance()->SetTunerEngineerInfoType(type);
}

// 0x002018d4 VServiceProxy::SetScreenShotFlag
void VServiceProxy::SetScreenShotFlag(bool flag) {
    QMutexLocker lock(&m_lock);
    m_screen_shot_flag = flag;
}

// 0x002018e4 VServiceProxy::GetScreenShotFlag
bool VServiceProxy::GetScreenShotFlag() const {
    QMutexLocker lock(&m_lock);
    return m_screen_shot_flag;
}

// 0x002018f4 VServiceProxy::SendScreenShot
void VServiceProxy::SendScreenShot() {
    VPageManager* pm = VPageManager::Instance();
    bool projection = false;
    if (pm) {
        const int cur = pm->GetCurrentScreen();
        projection = (cur == 1 || pm->IsScreenInStack(1) ||
                      cur == 0x1c || pm->IsScreenInStack(0x1c) ||
                      cur == 0x1d || pm->IsScreenInStack(0x1d));
    }
    const MediaProxyState& ms = VMediaProxy::Instance()->GetState();
    uint8_t path_copy[sizeof(ms.mount_path)];
    uint8_t path_len = ms.mount_path_len;
    if (path_len > sizeof(ms.mount_path)) path_len = sizeof(ms.mount_path);
    if (path_len > 0) memcpy(path_copy, ms.mount_path, path_len);
    uint8_t msg[256];
    uint16_t msg_len = 0;
    if (BuildServiceScreenShotMsg(projection, path_copy, path_len, msg, &msg_len)) {
        SendVmfMsg(msg, msg_len);
    }
}

// 0x00201a08 VServiceProxy::LaunchScreenShot
void VServiceProxy::LaunchScreenShot(uint8_t key) {
    if (key != 2) return;
    if (!VDisplayProxy::Instance()->GetPopupConsumedKey()) return;
    if (VMediaProxy::Instance()->GetState().mount_path_valid == 0) return;
    SendScreenShot();
    SetScreenShotFlag(true);
}

// 0x00201a58 VServiceProxy::enable_systeminfo_update_btn_send
void VServiceProxy::enable_systeminfo_update_btn_send() {
    QMutexLocker lock(&m_lock);
    m_systeminfo_update_btn_send = true;
}

// Leaf stub at 0x00201a6c (outside Ghidra export): VServiceProxy::disable_systeminfo_update_btn_send
void VServiceProxy::disable_systeminfo_update_btn_send() {
    QMutexLocker lock(&m_lock);
    m_systeminfo_update_btn_send = false;
}

// Leaf stub at 0x00201a80 (outside Ghidra export): VServiceProxy::get_systeminfo_update_btn_send
bool VServiceProxy::get_systeminfo_update_btn_send() const {
    QMutexLocker lock(&m_lock);
    return m_systeminfo_update_btn_send;
}

// 0x00201a90 VServiceProxy::CopylogtoSDHandler
// DEVIATION: checks OptLogGet() return value, closes created file handle, and
// copies cache files via stdio instead of system("cat ...") to avoid shell
// injection and fixed cmd-buffer overflow.
void VServiceProxy::CopylogtoSDHandler() {
    char sd_dir[256];
    memset(sd_dir, 0, sizeof(sd_dir));
    bool enabled = false;
    {
        QMutexLocker lock(&m_lock);
        if (OptLogGet(m_optlog) != 0) return;
        enabled = (m_optlog[0] & 0x20) != 0;
        if (enabled) {
            memcpy(sd_dir, m_optlog + 4, 255);
            sd_dir[255] = '\0';
        }
    }
    if (!enabled) return;

    char sd_file[256];
    memset(sd_file, 0, sizeof(sd_file));
    const int exists = FileExist("STD+6.5_DebugInfo", sd_dir, sd_file);
    if (exists < 0) return;
    if (exists == 0) {
        log_simple("INFO", " ==== HMI ==== INFO: SD card record file does not exist need create\n");
        printlog(3, "INFO", "control_logic/subsystem/service/vserviceproxy.cpp",
                 "CopylogtoSDHandler", 0x24d,
                 " ==== HMI ==== INFO: SD card record file does not exist need create\n");
        const time_t now = time(0);
        const struct tm* tp = localtime(&now);
        if (!tp) {
            log_simple("INFO", " ==== HMI ==== INFO: get local time failed");
            printlog(3, "INFO", "control_logic/subsystem/service/vserviceproxy.cpp",
                     "CopylogtoSDHandler", 0x252, " ==== HMI ==== INFO: get local time failed");
            return;
        }
        char stamp[16];
        memset(stamp, 0, sizeof(stamp));
        strftime(stamp, sizeof(stamp), "%G%m%d_%H%M%S", tp);
        const int n = snprintf(sd_file, sizeof(sd_file), "%s/STD+6.5_DebugInfo_%s.txt", sd_dir, stamp);
        if (n < 0 || static_cast<size_t>(n) >= sizeof(sd_file)) {
            return;
        }
        FILE* f = fopen(sd_file, "wb");
        if (!f) {
            log_simple("INFO", " ==== HMI ==== INFO: create file %s failure!\n", sd_file);
            printlog(3, "INFO", "control_logic/subsystem/service/vserviceproxy.cpp",
                     "CopylogtoSDHandler", 0x25b, " ==== HMI ==== INFO: create file %s failure!\n", sd_file);
            return;
        }
        fclose(f);
        log_simple("INFO", " ==== HMI ==== INFO: create file %s success!\n", sd_file);
        printlog(3, "INFO", "control_logic/subsystem/service/vserviceproxy.cpp",
                 "CopylogtoSDHandler", 0x260, " ==== HMI ==== INFO: create file %s success!\n", sd_file);
    }

    AppendAndTruncateFile("/tmp/DebugInfo_cachefile1.txt", sd_file);
    AppendAndTruncateFile("/tmp/DebugInfo_cachefile2.txt", sd_file);
    VAudioProxy::Instance()->onSetBeepCmd();
}

// 0x00201390 VServiceProxy::RecieveVmfMsg
void VServiceProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (!data) return;
    ServiceRxEvent ev;
    if (DecodeServiceVmfMsg(grp, sub, data, len, &ev)) {
        VServiceData* sd = VServiceData::Instance();
        VDisplayProxy* disp = VDisplayProxy::Instance();
        VDisplayTask* task = VDisplayTask::Instance();
        switch (ev.action) {
        case kServiceRxBeep:
            VAudioProxy::Instance()->onSetBeepCmd();
            break;
        case kServiceRxSwdlInfo0:
            sd->SetSwdlInfo(0, ev.text, ev.text_len);
            break;
        case kServiceRxSwdlInfo1:
            sd->SetSwdlInfo(1, ev.text, ev.text_len);
            break;
        case kServiceRxSwdlInfo2PushE4:
            sd->SetSwdlInfo(2, ev.text, ev.text_len);
            disp->PushPage(0xe4);
            break;
        case kServiceRxSwdlAbortPushE2:
            sd->SetDownloadTextType(4);
            disp->PushPage(0xe2);
            if (task) task->NotifySwdlClearProgressFlag();
            break;
        case kServiceRxSwdlDetail:
            sd->SetSwdlDetail(ev.text, ev.text_len);
            if (sd->GetSWDLProgressFlag() == 0) {
                sd->SetDownloadTextType(5);
                disp->PushPage(0xe2);
            } else {
                disp->PushPage(0xe3);
            }
            break;
        case kServiceRxSwdlClearProgress:
            if (task) task->NotifySwdlClearProgressFlag();
            break;
        case kServiceRxSwdlProgress:
            if (task) task->NotifySwdlProgress(ev.progress);
            break;
        default:
            break;
        }
        if (ev.set_update_btn_flag) {
            enable_systeminfo_update_btn_send();
        }
    }
    if (VDisplayTask* task = VDisplayTask::Instance()) {
        task->PostServiceMsg(grp, sub, data, len);
    }
}
