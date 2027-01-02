// Stock source: control_logic/vcontroltask.cpp
//
// Phase 2 ports the power and hard-key paths; Phase 3a adds the AM/FM
// notifications (AMFMsubsystemNotifyMsg). Every other stock slot (audio, media,
// BT, camera, source change, radio preset / MirrorLink timers, navigation
// notifications) and its signal are TODO(phase3); their notifications never
// reach this task yet.
#include "control_logic/vcontroltask.h"
#include "display/page/car/vcar_entry_main.h"
#include "display/vdisplaytask.h"

#include <string.h>

#include <QtCore/QMetaType>
#include <QtCore/QTimer>

#include "control_logic/input/vkeydriver.h"
#include "control_logic/mode/amfm/vamfmcmdfilter.h"
#include "control_logic/mode/amfm/vamfmnotifyfilter.h"
#include "control_logic/mode/audio/vaudiocmdfilter.h"
#include "control_logic/mode/audio/vaudionotifyfilter.h"
#include "control_logic/mode/camera/vcameranotifyfilter.h"
#include "control_logic/mode/display/vdisplaycmdfilter.h"
#include "control_logic/mode/ipcl/vipclnotifyfilter.h"
#include "control_logic/mode/media/vmedianotifyfilter.h"
#include "control_logic/mode/media/vmediacmdfilter.h"
#include "control_logic/mode/power/vpowernotifyfilter.h"
#include "control_logic/mode/vprehandlefilter.h"
#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/mode/amfm_filter_msg.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/media_proxy_state.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/subsystem/service/vserviceproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_gl.h"
#include "display/page/base/pagemanager.h"
#include "display/page/service/vservice_data.h"
#include "service/osal/osal_api.h"

#define CONTROL_LOG(func, line, ...)                                              \
    do {                                                                          \
        log_simple("INFO", __VA_ARGS__);                                          \
        printlog(3, "INFO", "control_logic/vcontroltask.cpp", func, line, __VA_ARGS__); \
    } while (0)

namespace {

// 0x009704e4 g_controlTask (set by the constructor, read by Instance).
VControlTask* g_controlTask = 0;

// Stock key code -> IPCL key table at 0x003ecb38 (identity for 0..13).
const unsigned kKeyMapSize = 14;

const uint8_t kKeyTuneUp = 7;
const uint8_t kKeyTuneDown = 8;
const uint8_t kKeyTune = 6;
const uint8_t kKeyVoice = 3;

// Key timer re-arm steps (0x00031ed8).
// VControlTask +0x74 with no unmount wait armed.
const int kUnmountNone = 0x11;

const int kKeyTick1 = 1000;
const int kKeyTick2 = 2000;
const int kKeyTick3 = 3000;

const uint8_t kPopKeyBlock = 0x2a;  // closed by a release while the HMI runs off
const uint8_t kAudioModePhone = 9;
const uint8_t kPlatformLowline = 2;
const int kRegionRow = 2;

// Group 0x6f (VAMFMProxy) notifications (items in amfm_filter_msg.h).
const uint8_t kGrpAmfm = 0x6f;
const uint8_t kAudioModeFm = 1;
const uint8_t kAudioModeAm = 2;

}  // namespace

// 0x0002fd18 VControlTask::VControlTask
// Stock builds fifteen filters (+0x20..+0x58); ours chain {audio, AM/FM,
// IPCL, power, media, camera} notify -> prehandle -> {audio, display,
// AM/FM, media} cmd, in stock order.
// TODO(phase3): VDisplayNotifyFilter, VBTNotify / VBTCmd and
// VSubsystemNotify, and their links.
VControlTask::VControlTask()
    : m_source_timer(0),
      m_key_timer(0),
      m_bapAckTimer(0), m_bapStartup(false),
      m_audio_req_timer(0),
      m_unmount_timer(0),
      m_safecode_lock_timer(0),
      m_safecode_assembly_timer(0),
      m_unmount_code(kUnmountNone),
      m_browse_play_mode_timer_active(0),
      m_key_tick_ms(0),
      m_audio_notify(0),
      m_ipcl_notify(0),
      m_prehandle(0),
      m_power_notify(0),
      m_media_notify(0),
      m_media_cmd(0),
      m_audio_cmd(0),
      m_camera_notify(0),
      m_display_cmd(0),
      m_amfm_notify(0),
      m_amfm_cmd(0),
      m_dev_sts_b45(0),
      m_dev_sts_b01(0),
      m_dev_sts_b23(0),
      m_dev_sts_b67(0),
      m_page_query(0),
      m_logged_bad_key(false),
      m_logged_bap_key(false) {
    m_audio_cmd = new VAudioCmdFilter(this);
    m_audio_notify = new VAudioNotifyFilter(this);
    m_display_cmd = new VDisplayCmdFilter(this);
    m_amfm_notify = new VAMFMNotifyFilter(this);
    m_amfm_cmd = new VAMFMCmdFilter(this);
    m_ipcl_notify = new VIPCLNotifyFilter(this);
    m_prehandle = new VPrehandleFilter(this);
    m_power_notify = new VPowerNotifyFilter(this);
    m_media_notify = new VMediaNotifyFilter(this);
    m_media_cmd = new VMediaCmdFilter(this);
    m_camera_notify = new VCameraNotifyFilter(this);

    m_prehandle->AddNextFilter(m_audio_cmd);
    m_prehandle->AddNextFilter(m_display_cmd);
    m_prehandle->AddNextFilter(m_amfm_cmd);
    m_prehandle->AddNextFilter(m_media_cmd);
    m_audio_notify->AddNextFilter(m_prehandle);
    m_amfm_notify->AddNextFilter(m_prehandle);
    m_ipcl_notify->AddNextFilter(m_prehandle);
    m_power_notify->AddNextFilter(m_prehandle);
    m_media_notify->AddNextFilter(m_prehandle);
    m_camera_notify->AddNextFilter(m_prehandle);
    g_controlTask = this;
}

// DEVIATION: stock never destroys VControlTask; ours frees the filters.
VControlTask::~VControlTask() {
    if (g_controlTask == this) {
        g_controlTask = 0;
    }
    delete m_camera_notify;
    delete m_media_notify;
    delete m_media_cmd;
    delete m_power_notify;
    delete m_prehandle;
    delete m_ipcl_notify;
    delete m_amfm_cmd;
    delete m_amfm_notify;
    delete m_display_cmd;
    delete m_audio_notify;
    delete m_audio_cmd;
    delete m_source_timer;
    delete m_key_timer;
    delete m_bapAckTimer;
    delete m_audio_req_timer;
    delete m_unmount_timer;
    delete m_safecode_lock_timer;
    delete m_safecode_assembly_timer;
}

// 0x00030054 VControlTask::Instance
VControlTask* VControlTask::Instance() {
    return g_controlTask;
}

// 0x00033c68 VControlTask::Init
void VControlTask::Init() {
    CONTROL_LOG("Init", 0x109, " ==== HMI ==== INFO: VControlTask::Init start");
    VPowerProxy::Instance()->Init();
    VDisplayProxy::Instance()->Init();
    VAudioProxy::Instance()->Init();
    VAMFMProxy::Instance()->Init();
    VMediaProxy::Instance()->Init();
    VMirrorLinkProxy::Instance()->Init();
    VCarPlayProxy::Instance()->Init();
    VBTProxy::Instance()->Init();
    VSubsystemProxy::Instance()->Init();
    VBAPProxy::Instance()->Init();
    VDiagProxy::Instance()->Init();
    VServiceProxy::Instance()->Init();
    VServiceAuxProxy::Instance()->Init();
    VSystemTimeCalendarProxy::Instance()->Init();
    VPSSProxy::Instance()->Init();
    VAppConnectProxy::Instance()->Init();
    VCarLifeProxy::Instance()->Init();
    VAppConnectPopupProxy::Instance()->Init();
    VAndroidAutoProxy::Instance()->Init();
    // DEVIATION: stock VPowerProxy calls VControlTask::Instance() directly;
    // ours hands it the sink. Done before VmfThread starts dispatching.
    VPowerProxy::Instance()->SetPowerNotifySink(this);
    // DEVIATION (ours): the PSS setup-read retry runs on this task's thread.
    VPSSProxy::Instance()->SetSetupReadRetryThread(Thread());
    RegisterSignals();
    emit SigInitialize();
    CONTROL_LOG("Init", 0x121, " ==== HMI ==== INFO: VControlTask::Init end");
}

// 0x0003399c VControlTask::RegisterSignals
// Name is ours. TODO(phase3): the other thirteen stock connections
// (subsystem, audio, media, display, camera, BT, source change,
// backlight delay, BAP language, radio preset and MirrorLink timers, navi).
void VControlTask::RegisterSignals() {
    qRegisterMetaType<FILTER_MSG>("FILTER_MSG");
    connect(this, SIGNAL(SigInitialize()), this, SLOT(InitializeSlot()));
    connect(this, SIGNAL(SigAMFMsubsystemNotify(FILTER_MSG)), this, SLOT(AMFMsubsystemNotifySlot(FILTER_MSG)));
    connect(this, SIGNAL(SigAudiosubsystemNotify(FILTER_MSG)), this, SLOT(AudiosubsystemNotifySlot(FILTER_MSG)));
    connect(this, SIGNAL(SigBtAudioLost()), this, SLOT(BtAudioLostSlot()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigBtHandover(bool)), this, SLOT(BtHandoverSlot(bool)), Qt::QueuedConnection);
    connect(this, SIGNAL(SigBtCallState(bool, bool)), this, SLOT(BtCallStateSlot(bool, bool)), Qt::QueuedConnection);
    connect(this, SIGNAL(SigBtRing(bool)), this, SLOT(BtRingSlot(bool)), Qt::QueuedConnection);
    connect(this, SIGNAL(SigVolumeKey(unsigned char, unsigned char)), this,
            SLOT(VolumeKeySlot(unsigned char, unsigned char)), Qt::QueuedConnection);
    connect(this, SIGNAL(SigBtSteeringKey(unsigned char)), this, SLOT(BtSteeringKeySlot(unsigned char)),
            Qt::QueuedConnection);
    connect(this, SIGNAL(SigMediaSubsystemNotifyMsg(FILTER_MSG)), this, SLOT(MediasubsystemNotifySlot(FILTER_MSG)));
    connect(this, SIGNAL(SigCameraSubsystemNotifyMsg(FILTER_MSG)), this, SLOT(CamerasubsystemNotifySlot(FILTER_MSG)));
    connect(this, SIGNAL(SigPowerSubsystemNotifyMsg(FILTER_MSG)), this, SLOT(PowersubsystemNotifySlot(FILTER_MSG)));
    connect(this, SIGNAL(SigKeySubsystemNotifyMsg(FILTER_MSG)), this, SLOT(KeysubsystemNotifySlot(FILTER_MSG)));
    // DEVIATION: stock key drivers call KeyDriverNotifySlot directly on their
    // own thread; ours queue it to the task thread (PostKeyEvent).
    connect(this, SIGNAL(SigKeyDriverNotify(unsigned short, int)), this, SLOT(KeyDriverNotifySlot(unsigned short, int)),
            Qt::QueuedConnection);
    connect(this, SIGNAL(SigMediaSrcChangeByBrw(int)), this, SLOT(SwitchMediaSource(int)), Qt::QueuedConnection);
    // Stock connects SigIgdtRefreshNotify in VDisplayTask (Task 9).
}

// 0x00030064 VControlTask::Run
void VControlTask::Run() {
    Start();
    CONTROL_LOG("Run", 0x9b, " ==== HMI ==== INFO: VControlTask::Run");
    LogThread();
}

// 0x00035624 VControlTask::InitializeSlot
// TODO(phase3): the other fourteen stock timers (source, popup, scan, play
// command, BT connect, audio request, ...).
void VControlTask::InitializeSlot() {
    m_source_timer = new QTimer(0);
    connect(m_source_timer, SIGNAL(timeout()), this, SLOT(HMISourceTimeSlot()));
    m_key_timer = new QTimer(0);
    connect(m_key_timer, SIGNAL(timeout()), this, SLOT(HMIKeyTimeOutSlot()));
    m_bapAckTimer = new QTimer(0);
    connect(m_bapAckTimer, SIGNAL(timeout()), this, SLOT(BapAckTimeOutSlot()));
    connect(this, SIGNAL(SigBapAckTimerCtl(int,bool)), this, SLOT(StartBapAckTimer(int,bool)), Qt::QueuedConnection);
    m_audio_req_timer = new QTimer(0);
    connect(m_audio_req_timer, SIGNAL(timeout()), this, SLOT(AudioRequesetTimeOutSlot()));
    connect(this, SIGNAL(SigAudioRequestTimerCtl(int)), this, SLOT(AudioRequestTimerCtlSlot(int)),
            Qt::QueuedConnection);
    m_unmount_timer = new QTimer(0);
    connect(m_unmount_timer, SIGNAL(timeout()), this, SLOT(UnmountingTimeOutSlot()));
    connect(this, SIGNAL(SigUnmountingTimerCtl(int)), this, SLOT(UnmountingTimerCtlSlot(int)));
    m_safecode_lock_timer = new QTimer(0);
    connect(m_safecode_lock_timer, SIGNAL(timeout()), this, SLOT(OnSafeCodeLockTimeout()));
    connect(this, SIGNAL(SigSafeCodeLockTimerCtl(bool)), this, SLOT(SafeCodeLockTimerCtlSlot(bool)),
            Qt::QueuedConnection);
    m_safecode_assembly_timer = new QTimer(0);
    connect(m_safecode_assembly_timer, SIGNAL(timeout()), this, SLOT(OnSafeCodeAssemblyTimeout()));
    connect(this, SIGNAL(SigSafeCodeAssemblyTimerCtl()), this, SLOT(SafeCodeAssemblyTimerCtlSlot()),
            Qt::QueuedConnection);
}

void VControlTask::SetPageQuery(IPageQuery* query) {
    m_page_query = query;
}

void VControlTask::PostBtAudioLost() {
    emit SigBtAudioLost();
}

void VControlTask::BtAudioLostSlot() {
    const int mode = GetAudioMode();
    if (mode == 8) return;  // 0xbf794 keeps the selected BT overview on disconnect.
    if (GetRegionMode() != 2) {
        RemoveAudioMode(8);
        RemoveMainPage(8);
        return;
    }
    FILTER_MSG msg;
    msg.Reset();
    msg.valid = kFilterCmd;
    msg.type = 2;
    msg.para[0] = 4;
    msg.para[1] = 0x0b;
    m_audio_notify->DispatchMsg(msg);
    if (GetActualAudioChannel() == 8) RemoveMainPage(8);
}

void VControlTask::BtHandoverSlot(bool visible) {
    if (visible && GetPopPageState(0x26) != 1) ShowPopPage(0x26);
    else if (!visible) ForceClosePopPage(0x26);
}

void VControlTask::PostBtCallState(bool incoming, bool present) {
    emit SigBtCallState(incoming, present);
}

void VControlTask::PostBtRing(bool internal_ring) {
    emit SigBtRing(internal_ring);
}

void VControlTask::BtRingSlot(bool internal_ring) {
    VPowerProxy* power = VPowerProxy::Instance();
    if (!power->IsAccOn()) return;
    const uint8_t target = internal_ring ? 0x0e : 0x11;
    if (GetAudioMode() != target) {
        SetAudioMode(target);
        power->SendBtTelephoneStatus(1);
    }
}

void VControlTask::BtCallStateSlot(bool incoming, bool present) {
    VPowerProxy* power = VPowerProxy::Instance();
    power->SetBtCallInterrupt(present);
    const int mode = GetAudioMode();
    if (!present) {
        ForceClosePopPage(0x2f);
        ForceClosePopPage(0x26);
        ForceClosePopPage(0x1c);
        // During HFP the queue head tracks removals and band changes; ringtone
        // (0x0e / 0x11) is removed from the audio stack like stock 0x0003e68c.
        if (mode == 0x0e || mode == 0x11) RemoveAudioMode(mode);
        else if (mode == 9) SetAudioMode(GetSecondaryAudioChannel());
        power->SendBtTelephoneStatus(0);
    } else if (incoming) {
        if (GetBaseScreen() != 0x63 || GetCurrentScreen() != 0x63) ShowPopPage(0x2f);
    } else {
        ForceClosePopPage(0x2f);
        if (mode != 9) {
            SetAudioMode(9);
            power->SendBtTelephoneStatus(1);
        }
    }
}

void VControlTask::PostVolumeKey(uint8_t operation, uint8_t steps) {
    if (steps && (operation == 2 || operation == 3)) emit SigVolumeKey(operation, steps);
}

void VControlTask::VolumeKeySlot(unsigned char operation, unsigned char steps) {
    if (VPowerProxy::Instance()->GetECallMuteStatus()) return;
    VAudioProxy* audio = VAudioProxy::Instance();
    if (audio->GetVolumeFocus()) return;
    audio->SetSetting(0, steps, operation);
    ShowPopPage(0x88);
    ResetPopTimer(0x88);
}

// 0x00032ab8 VControlTask::BAPsubsystemNotifyMsg
void VControlTask::BAPsubsystemNotifyMsg(uint8_t sub, const uint8_t* data, uint16_t len) {
    if (sub == 6 && len >= 4 && data[2] == 3 && VBAPProxy::Instance()->KeysEnabled()) {
        if (data[3] == 11 || data[3] == 12) PostVolumeKey(data[3] - 9, 1);
    } else if ((sub == 11 || sub == 12) && len) {
        const uint8_t mode = sub == 11 ? 9 : 8;
        if (data[0] == 1) SetAudioMode(mode);
        else if (data[0] == 2) RemoveAudioMode(mode);
    }
}

void VControlTask::BtSteeringKeySlot(unsigned char key) {
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->IsPhoneFunctionAvailable() || VPowerProxy::Instance()->GetECallMuteStatus()) return;
    const BtState state = bt->GetState();
    const BtDevice* phone = state.Connected(kBtProfileHfp);
    if (!phone) {
        if (key == 0x3f) {
            bt->SetBtSourcePage(static_cast<uint8_t>(GetBaseScreen()));
            VDisplayProxy::Instance()->PushPage(0x07);
        }
        return;
    }
    if (state.call_count == 0 && key == 0x5e) {
        InsertPage(4);
        return;
    }
    if (GetPlatformType() != 1 || state.call_count != 1 || IsScreenShown(0x63)) return;
    const BtCall* call = state.CurrentCall();
    if (call) bt->SendCommand(BtSteeringCallCommand(key, call->state, state.private_audio));
}

void VControlTask::PostKeyEvent(uint8_t code, uint8_t state) {
    emit SigKeyDriverNotify(code, state);
}

// 0x00033244 VControlTask::KeySubsystemNotifyMsg
void VControlTask::KeySubsystemNotifyMsg(const FILTER_MSG& msg) {
    emit SigKeySubsystemNotifyMsg(msg);
}

// 0x00030728 VControlTask::StartHMISourceTimer
void VControlTask::StartHMISourceTimer(int ms) {
    if (m_source_timer) m_source_timer->start(ms);
}

// 0x00031ef0 VControlTask::HMISourceTimeSlot
void VControlTask::HMISourceTimeSlot() {
    const int mode = GetAudioMode();
    const bool tuner = mode == 1 || mode == 2;
    if (!tuner && (mode < 4 || mode > 8)) return;
    const uint8_t screen = tuner ? 0x52 : 0xf9;
    if (GetCurrentScreen() == screen || (HasScreenEntry(screen) && IsScreenInStack(screen))) {
        InsertPage(tuner ? 1 : 2);
        m_source_timer->stop();
    }
}

// 0x000306e0 VControlTask::StartKeyTimer
void VControlTask::StartKeyTimer(int ms) {
    if (m_key_timer == 0) {
        return;
    }
    if (m_key_timer->isActive()) {
        m_key_timer->stop();
    }
    m_key_timer->start(ms);
    m_key_tick_ms = ms;
}

// 0x00030768 VControlTask::StopKeyTimer
void VControlTask::StopKeyTimer() {
    if (m_key_timer != 0 && m_key_timer->isActive()) {
        m_key_timer->stop();
    }
}

// DEVIATION: stock starts the QTimer directly from the caller's thread (the
// setup page runs on VDisplayTask); ours stores the code and queues the start
// to the task thread, which owns the timer.
// 0x00034488 VControlTask::StartBapAckTimer
// DEVIATION: serialize start and stop on the task thread. Zero means stop.
void VControlTask::StartBapAckTimer(int ms, bool startup) {
    if (!ms) {
        StopBapAckTimer();
        return;
    }
    m_bapStartup = startup;
    m_bapAckTimer->start(ms);
}

// 0x000344c8 VControlTask::StopBapAckTimer
void VControlTask::StopBapAckTimer() {
    m_bapAckTimer->stop();
}

// 0x000344d8 VControlTask::BapAckTimeOutSlot
void VControlTask::BapAckTimeOutSlot() {
    VBAPProxy::Instance()->SendBapPowerRequest(m_bapStartup);
}

// 0x000343e0 VControlTask::StartAudioRequestTimer
// DEVIATION: serialize start/stop on the task thread via queued signal because
// VPowerProxy::WS_RUNNING and PowersubsystemNotifyMsg run on the VMF thread.
void VControlTask::StartAudioRequestTimer(int ms) {
    emit SigAudioRequestTimerCtl(ms > 0 ? ms : 200);
}

void VControlTask::StopAudioRequestTimer() {
    emit SigAudioRequestTimerCtl(0);
}

void VControlTask::AudioRequestTimerCtlSlot(int ms) {
    if (m_audio_req_timer == 0) return;
    if (m_audio_req_timer->isActive()) m_audio_req_timer->stop();
    if (ms > 0) m_audio_req_timer->start(ms);
}

// 0x00034428 VControlTask::AudioRequesetTimeOutSlot
void VControlTask::AudioRequesetTimeOutSlot() {
    CONTROL_LOG("AudioRequesetTimeOutSlot", 0x10eb,
                " ==== HMI ==== INFO: [HMI ERROR]Can't receive audio mode form vip, retry");
    VAudioProxy::Instance()->OnGetAudioModeFromVIP();
}

// 0x00031e58 VControlTask::StartUnmountingTimer
void VControlTask::StartUnmountingTimer(int ms, int code) {
    __sync_lock_test_and_set(&m_unmount_code, code);
    emit SigUnmountingTimerCtl(ms > 0 ? ms : 1);
}

// 0x00031e9c VControlTask::StopUnmountingTimer
void VControlTask::StopUnmountingTimer() {
    __sync_lock_test_and_set(&m_unmount_code, kUnmountNone);
    emit SigUnmountingTimerCtl(0);
}

// Ours: the task-thread half of Start / StopUnmountingTimer.
void VControlTask::UnmountingTimerCtlSlot(int ms) {
    if (m_unmount_timer == 0) return;
    if (m_unmount_timer->isActive()) m_unmount_timer->stop();
    if (ms > 0) m_unmount_timer->start(ms);
}

// The device did not go away within the wait: popup 0x21 with the wait code
// as its message.
// 0x00031dfc VControlTask::UnmountingTimeOutSlot
void VControlTask::UnmountingTimeOutSlot() {
    const int code = __sync_lock_test_and_set(&m_unmount_code, kUnmountNone);
    if (code == kUnmountNone) return;
    if (code - 2u < 3) {
        VPageManager::Instance()->SetPopupMessage(code);
        VDisplayProxy::Instance()->ShowPopPage(0x21);
    }
    if (m_unmount_timer && m_unmount_timer->isActive()) m_unmount_timer->stop();
}

// 0x00031ed8 VControlTask::HMIKeyTimeOutSlot
void VControlTask::HMIKeyTimeOutSlot() {
    if (m_ipcl_notify == 0) {
        return;
    }
    const int tick = m_key_tick_ms;
    m_ipcl_notify->KeyTimeout(static_cast<uint32_t>(tick));
    if (tick == kKeyTick1) {
        StartKeyTimer(kKeyTick1);
    } else if (tick == kKeyTick2) {
        StartKeyTimer(kKeyTick3);
    } else if (tick == kKeyTick3) {
        StartKeyTimer(5000);
    }
}

// 0x000322bc VControlTask::KeyDriverNotifySlot
// Turns a driver key into {notify, 3, {4, 1, key, 1 press | 2 release}} for
// the IPCL filter, after the HMI-off, diagnostics and knob gates.
// TODO(phase3): display mode 1 with region 2 (MirrorLink, 0x00051b74)
// routes only the tune key to 0x00051c40; CarPlay (screen 0x1d), Android
// Auto (screen 1) and CarLife (screen 0x1c) take keys 6..8 first; phone
// audio handles the keys outside {1..6, 10}.
void VControlTask::KeyDriverNotifySlot(unsigned short code, int value) {
    CONTROL_LOG("KeyDrvierSubsystemNotifyMsg", 0xcf2,
                " ==== HMI ==== INFO: VControlTask::KeySubsystemNotifyMsg===============key_code=%d,key_value=%d", code,
                value);
    if (code >= kKeyMapSize) {
        // DEVIATION: stock indexes its key table without a bound.
        if (!m_logged_bad_key) {
            m_logged_bad_key = true;
            CONTROL_LOG("KeyDrvierSubsystemNotifyMsg", 0xcf2, " ==== HMI ==== WARN: key code %d dropped (logged once)", code);
        }
        return;
    }
    VPowerProxy* power = VPowerProxy::Instance();
    VDisplayProxy* display = VDisplayProxy::Instance();
    FILTER_MSG msg;
    msg.Reset();
    msg.valid = kFilterNotify;
    msg.type = 3;
    msg.para[0] = kFilterSubIpcl;
    msg.para[1] = 1;
    const uint8_t key = static_cast<uint8_t>(code);  // identity key table
    msg.para[2] = key;
    if (value == 0) {
        msg.para[3] = 2;
        if (power->IsHMIOn() == 1) {
            display->UpdateBacklight();
        }
    } else if (value == 1) {
        msg.para[3] = 1;
        if (power->IsHMIOn() == 1) {
            display->ClearBacklightTimer();
            if (key == kKeyTuneUp || key == kKeyTuneDown) {
                display->UpdateBacklight();
            }
        }
    }

    if (power->IsHMIOn() == 0 && power->GetTempProtect() == 0) {
        if ((msg.para[3] == 2 && (key == kKeyVoice || key == kKeyTune)) || key == kKeyTuneUp || key == kKeyTuneDown) {
            if (VDisplayTask* task = VDisplayTask::Instance()) task->ScheduleBacklight(300);
            CONTROL_LOG("KeyDrvierSubsystemNotifyMsg", 0xdb6,
                        " ==== HMI ==== INFO: VControlTask::KeySubsystemNotifyMsg=======3333=====");
        }
        if (key >= kKeyTune && key <= kKeyTuneDown) {
            return;
        }
    }
    if (ShouldSwallowHardKeyForDiag(VDiagProxy::Instance()->GetDiagMode(),
                                    VDiagProxy::Instance()->GetEolTouchBlock())) {
        return;
    }

    if (key == kKeyTuneUp || key == kKeyTuneDown) {
        // The knob never enters the filter chain: pages get (key, 3).
        CONTROL_LOG("KeyDrvierSubsystemNotifyMsg", 0xdc8,
                    " ==== HMI ==== FOR_FREEZE: 533269 KeyDrvierSubsystemNotifyMsg IPCL_HARDKEY_TUNE_UP/IPCL_HARDKEY_TUNE_DOWN");
        if (hmi_wrapper_igdt_get_mutihardkey_permit()) {
            emit SigKeyEventNotify(key, 3);
        }
        NotifyBapKey(key, 4);
        return;
    }

    if (power->GetHmiRunFlag() == 0 && power->GetRemoteWakeFlag() == 0) {
        // Before the HMI runs only the tune key (and keys in phone audio)
        // reach the filters; a release of a page key closes popup 0x2a.
        const bool page_key = key == 1 || key == 2 || key == 4 || key == 5 || key == 10;
        const bool voice_counts = key == kKeyVoice && power->GetPlatformType() == kPlatformLowline;
        if ((page_key || voice_counts) && msg.para[3] == 2) {
            display->ClosePage(kPopKeyBlock);
        }
        if (VAudioProxy::Instance()->GetAudioMode() != kAudioModePhone && key != kKeyTune) {
            return;
        }
    }
    emit SigKeySubsystemNotifyMsg(msg);
}

// 0x0003356c VControlTask::KeysubsystemNotifySlot
// TODO(phase3): display mode 1 with region 2 (0x00051b74) drops the key.
void VControlTask::KeysubsystemNotifySlot(FILTER_MSG msg) {
    CONTROL_LOG("KeysubsystemNotifySlot", 0xe83, " ==== HMI ==== INFO: VControlTask::KeysubsystemNotifySlot msg.para[2]=%d",
                msg.para[2]);
    m_ipcl_notify->DispatchMsg(msg);
}

// Stock feeds the AM/FM notifications to the +0x4c filter (VAMFMNotifyFilter).
// 0x000333e8 VControlTask::AMFMsubsystemNotifySlot
void VControlTask::AMFMsubsystemNotifySlot(FILTER_MSG msg) {
    m_amfm_notify->DispatchMsg(msg);
}

// VMF thread, VmfThread listener mutex held (inside VMediaProxy::RecieveVmfMsg):
// only VMediaProxy state is updated and the message is queued. Every message
// becomes {notify, 3 (4 for 0x1a / 0x1b), {7, kind, arg1, arg2}}; items other
// than 0x16 / 0x17 / 0x1a / 0x1b carry kind 0.
// DEVIATION: data bytes are read only when len covers them.
// 0x00033fc0 VControlTask::MediasubsystemNotifyMsg
void VControlTask::MediasubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    (void)sub;
    if (data == 0) return;
    FILTER_MSG msg;
    msg.Reset();
    msg.valid = kFilterNotify;
    msg.type = 3;
    msg.para[0] = 7;
    if (grp == 0x2a && len >= 1) {
        MediaSubsystemEvent event;
        switch (data[0]) {
        case 0x00:  // MSG_MEDIA_APP_DEVICE_STATE_RET
            if (len >= 2) {
                VMediaProxy::Instance()->ClearRemovedDeviceReady(data[1]);  // 0x00033f20
                VMediaProxy::Instance()->SetDeviceState(data[1]);
            }
            {
                // The unmount the setup page asked for is done: stop the
                // wait and show popup 0x1d with message 5 / 6 / 7.
                // DEVIATION: stock tests the timer's active flag; ours claims
                // the armed code atomically, so the timeout cannot also fire.
                VAudioProxy* audio = VAudioProxy::Instance();
                const int code = __sync_fetch_and_add(&m_unmount_code, 0);
                const int message = MediaUnmountDoneMessage(code, audio->IsMediaDeviceAvailable(3),
                                                            audio->IsMediaDeviceAvailable(2),
                                                            audio->IsMediaDeviceAvailable(1));
                if (message != 0 && __sync_bool_compare_and_swap(&m_unmount_code, code, kUnmountNone)) {
                    emit SigUnmountingTimerCtl(0);
                    VPageManager::Instance()->SetPopupMessage(message);
                    VDisplayProxy::Instance()->ShowPopPage(0x1d);
                }
            }
            break;
        case 0x18:  // MSG_MEDIA_APP_DEVICE_LOAD_MODE_RET
            if (len >= 3) {
                VDisplayProxy* display = VDisplayProxy::Instance();
                VPowerProxy* power = VPowerProxy::Instance();
                const int state = power->GetPowerState();
                if (data[2] == 0x60) {  // disc loading
                    if (state == 3 || state == 6 || power->GetRemoteWakeFlag()) {
                        display->ShowPopPage(0x61);
                        display->ResetPopTimer(0x61);
                    }
                } else if (data[2] == 0x20) {  // ejected
                    display->ClosePage(0x5e);
                }
            }
            break;
        default:
            if (DecodeMediaSubsystemEvent(data, len, &event)) {
                msg.type = (data[0] == 0x1a || data[0] == 0x1b) ? 4 : 3;
                msg.para[1] = event.kind;
                msg.para[2] = event.arg1;
                msg.para[3] = event.arg2;
            }
            break;
        }
    }
    emit SigMediaSubsystemNotifyMsg(msg);
}

void VControlTask::MediasubsystemNotifySlot(FILTER_MSG msg) {
    m_media_notify->DispatchMsg(msg);
}

// 0x00033298 VControlTask::PowersubsystemNotifySlot
void VControlTask::PowersubsystemNotifySlot(FILTER_MSG msg) {
    m_power_notify->DispatchMsg(msg);
}

void VControlTask::EmitPowerMsg(const FILTER_MSG& msg) {
    emit SigPowerSubsystemNotifyMsg(msg);
}

void VControlTask::EmitUpdatePushup() {
    emit SigUpdatePushup();
}

// VMF thread, VmfThread listener mutex held: only VAudioProxy state is read /
// updated and the message is queued.
// DEVIATION: stock forwards other groups as {2, len + 1, {5, 0}}; its only
// caller (VAMFMProxy::RecieveVmfMsg 0x000ae28c) passes group 0x6f alone, so
// ours drops them as Phase 2 did.
// 0x000308d8 VControlTask::AudiosubsystemNotifyMsg
void VControlTask::AudiosubsystemNotifyMsg(uint8_t grp, uint8_t, const uint8_t* data, uint16_t len) {
    if (!data || !len) return;
    FILTER_MSG msg;
    msg.Reset();
    msg.valid = kFilterNotify;
    msg.para[0] = 9;
    if (grp == 0x3d && (data[0] == 0xc1 || data[0] == 0xc2) && len >= 3) {
        msg.type = 2;
        msg.para[1] = data[2];
    }
    emit SigAudiosubsystemNotify(msg);
}

// 0x00033394 VControlTask::AudiosubsystemNotifySlot
void VControlTask::AudiosubsystemNotifySlot(FILTER_MSG msg) {
    m_audio_notify->DispatchMsg(msg);
}

// 0x0003098c VControlTask::AMFMsubsystemNotifyMsg
void VControlTask::AMFMsubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    (void)sub;
    if (data == 0 || grp != kGrpAmfm) {
        return;
    }
    const uint8_t audio_mode = VAudioProxy::Instance()->GetAudioMode();
    FILTER_MSG msg;
    const uint8_t item = PackAmfmFilterMsg(data, len, &msg);
    if (item == kAmfmNotifyBandChanged) {
        const uint8_t band = len >= 2 ? data[1] : 0;
        CONTROL_LOG("AMFMsubsystemNotifyMsg", 0x368,
                    " ==== HMI ==== INFO: VControlTask::AMFMsubsystemNotifyMsg::MSG_TUNER_BAND_CHANGED: %d", band);
        if (audio_mode == kAudioModeFm || audio_mode == kAudioModeAm) {
            // Band 1 is FM; anything else switches the source to AM.
            const uint8_t mode = band == 1 ? kAudioModeFm : kAudioModeAm;
            VAudioProxy::Instance()->SetTargetPrimaryAudioChannel(mode);
            VAudioProxy::Instance()->InsertAudioMode(mode);
        } else {
            const uint8_t secondary = VAudioProxy::Instance()->GetSecondaryAudioChannel();
            if (secondary == 1 || secondary == 2) SetSecondaryAudioChannel(band == 1 ? 1 : 2);
        }
    }
    emit SigAMFMsubsystemNotify(msg);
}

// 0x00034630 VControlTask::PowersubsystemNotifyMsg
// VMF thread, VmfThread listener mutex held: only proxy state is touched and
// the message is queued to the task thread.
// DEVIATION: data bytes are read only when len covers them (stock does not
// check).
void VControlTask::PowersubsystemNotifyMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    if (data == 0) {
        return;
    }
    FILTER_MSG msg;
    msg.Reset();
    msg.valid = kFilterNotify;
    msg.type = 3;
    msg.para[0] = kFilterSubPower;
    const bool row_lowline = VAppConnectProxy::Instance()->GetRegionMode() == kRegionRow &&
                             VPowerProxy::Instance()->GetPlatformType() == kPlatformLowline;

    if (grp == 0x0d) {
        // VIP aux-in detect: para {2, 3, state} (aux status).
        if (sub == 8 && !row_lowline && len >= 1) {
            msg.para[1] = 3;
            msg.para[2] = data[0];
        }
        EmitPowerMsg(msg);
        return;
    }
    if (grp == 0x0c) {
        if (sub == 4 && len >= 2) {
            // TODO(phase3): device plug / unplug turns into source commands
            // ({1, 2, {0x0c|0x04|0x05|0x03, 1|4}}) from the +0xd1..+0xd4 edges.
            const uint8_t b = data[1];
            m_dev_sts_b01 = b & 3;
            m_dev_sts_b23 = (b & 0x0c) >> 2;
            m_dev_sts_b45 = (b & 0x30) >> 4;
            m_dev_sts_b67 = b >> 6;
        }
        EmitPowerMsg(msg);
        return;
    }
    if (grp == 0x6e) {
        if (sub == 1 && len >= 5) {
            const VPowerProxy* power = VPowerProxy::Instance();
            const BtState state = VBTProxy::Instance()->GetState();
            const BtCall* call = state.CurrentCall();
            const bool active = call && (call->state == 1 || call->state == 2);
            emit SigBtHandover(active && power->IsAccOn() && power->GetIgnitionStatus() == 0 &&
                               (data[1] | data[2] | data[3] | data[4]));
        }
        EmitPowerMsg(msg);
        return;
    }
    if (grp != 0x74) {
        return;
    }
    if (sub != 1 || len < 1) {
        EmitPowerMsg(msg);
        return;
    }
    const uint8_t id = data[0];
    if (id == 0x82) {
        // MSG_VIPHMI_APHMI_AUX_STATE: para {2, 3, state}.
        if (!row_lowline && len >= 2) {
            msg.para[1] = 3;
            msg.para[2] = data[1];
        }
        EmitPowerMsg(msg);
        return;
    }
    if (id == 0x81 && len >= 5) {
        // MSG_VIPHMI_APHMI_AUDIO_MODE {0x81, cur, target, main page, prev page}.
        StopAudioRequestTimer();
        VPowerProxy* power = VPowerProxy::Instance();
        VAudioProxy* audio = VAudioProxy::Instance();
        const int audio_mode = audio->GetAudioMode();
        if (audio_mode == 0x0e || audio_mode == 0x11 || audio_mode == 9 || audio_mode == 0x0d) {
            // Stock 0x00034818: these audio modes keep the current page; only
            // the start-up handshake runs, and nothing reaches the filters.
            if (IgdtFirstFrameSwapped()) {
                power->SendWakeStateToPowerAgent(2);
            }
            power->SetStartupDone(2);
            power->GetPwrCurStateToPowerAgent();
            // TODO(phase3): 0x000345dc -> 0x000540b0.
            return;
        }
        // The current primary audio channel is the VIP's current source
        // (stock 0x00034d04); the RUN power mode later builds its connection
        // and shows its main page (VPowerProxy::HandleRunMode).
        uint8_t source = data[1];
        const bool bt_disabled = (source == 8 || source == 0x0d) && !VBTProxy::Instance()->IsBtFunctionAvailable();
        if (bt_disabled || source < 1 || source > 0x10) {
            source = 1;
        } else if ((source == 5 || source == 6) && !power->HasUsbDevice()) {
            source = data[2];
        } else if (source == 4 && GetRegionMode() != 2 && !m_dev_sts_b23) {
            source = data[2];
        } else if (source == 7 && !m_dev_sts_b45) {
            source = GetRegionMode() == 2 ? 0x10 : data[2];
        }
        if (source < 1 || source > 16) source = 1;
        audio->SetCurPrimaryAudioChannel(source);
        audio->SyncAudioModeFromPSS(data[2]);
        audio->SyncAudioModeFromPSS(source);
        VDisplayProxy* display = VDisplayProxy::Instance();
        int main_page = data[3];
        if (main_page == 8) {
            // The App-Connect menu needs a connected phone; else the
            // no-connection page.
            if (!VAppConnectProxy::Instance()->IsAppDeviceConnected()) {
                main_page = 9;
            }
        } else if (main_page == 0) {
            main_page = 1;
        }
        if (bt_disabled) main_page = 1;
        else if ((main_page == 4 || main_page == 10) && !VBTProxy::Instance()->IsPhoneFunctionAvailable())
            main_page = (source >= 3 && source <= 8) || source == 16 ? 2 : 1;
        display->SetMainPageValue(main_page);
        display->SetPrevMainPageValue(data[4]);
        CONTROL_LOG("PowersubsystemNotifyMsg", 0x5fc,
                    " ==== HMI ==== INFO: VControlTask::PowersubsystemNotifyMsg::MSG_VIPHMI_APHMI_AUDIO_MODE %d %d %d %d",
                    data[1], data[2], data[3], data[4]);
        // Wake state 2 only once the first frame was swapped; before that the
        // swap itself reports it (IgdtSwap, 0x00326b3c -> 0x000560e4).
        if (IgdtFirstFrameSwapped()) {
            power->SendWakeStateToPowerAgent(2);
        }
        power->SetStartupDone(2);
        power->GetPwrCurStateToPowerAgent();
        // TODO(phase3): 0x000345dc -> 0x000540b0.
        EmitPowerMsg(msg);
        return;
    }
    if (id == 0x83 && len >= 2) {
        // Phone subset of stock VIPKeyControl (0x000576b0).
        if (data[1] == 0x5e || data[1] == 0x9e || data[1] == 0x3f) emit SigBtSteeringKey(data[1]);
        // Steering-wheel / VIP key events.
        if ((data[1] == 'U' || data[1] == 'V') && !VPowerProxy::Instance()->GetECallMuteStatus() &&
            (IsHMIOn() || VPowerProxy::Instance()->GetRemoteWakeFlag())) {
            msg.para[2] = data[1] == 'U' ? 2 : 3;
            PostVolumeKey(msg.para[2], 1);
            NotifyBapKey(data[1] == 'U' ? 11 : 12, 0);
        } else if (data[1] == 'S') {
            msg.para[1] = 4;
            msg.para[2] = 0;
            NotifyBapKey(9, 4);
        } else if (data[1] == 0x93) {
            msg.para[1] = 4;
            msg.para[2] = 1;
            NotifyBapKey(9, 5);
        }
    }
    EmitPowerMsg(msg);
}

// 0x00036270 VControlTask::OnIgdtRefreshNotify
// TODO(phase3): for screen 0xdf, closes the camera (0x0004bdb4, 0x0004d20c)
// unless the BAP RVC mode (0x000b6ca8) is 3..5.
void VControlTask::OnIgdtRefreshNotify(unsigned char scr_id) {
    (void)scr_id;
}

// 0x00032a60 VControlTask::NotifyDisplayKey
// Name is ours. TODO(phase3): dropped in display mode 1 with region 2
// (0x00051b74).
void VControlTask::NotifyDisplayKey(uint8_t key, uint8_t state) {
    emit SigKeyEventNotify(key, state);
}

// TODO(phase3): VBAPProxy 0x000b014c reports hard keys to the cluster.
void VControlTask::NotifyBapKey(uint8_t key, uint8_t state) {
    if (!m_logged_bap_key) {
        m_logged_bap_key = true;
        CONTROL_LOG("NotifyBapKey", 0, " ==== HMI ==== INFO: BAP key report (%d,%d) is phase 3 (logged once)", key, state);
    }
}

void VControlTask::SetMainPage(int audio_src, int force) {
    VDisplayProxy::Instance()->SetMainPage(audio_src, force);
}

void VControlTask::InsertPage(int page_id) {
    VDisplayProxy::Instance()->InsertPage(page_id);
}

void VControlTask::ShowPopPage(uint8_t pop_id) {
    VDisplayProxy::Instance()->ShowPopPage(pop_id);
}

void VControlTask::ClosePopPage(uint8_t pop_id) {
    VDisplayProxy::Instance()->ClosePage(pop_id);
}

int VControlTask::GetTopPopPage() const {
    return VDisplayProxy::Instance()->GetTopPopPage();
}

void VControlTask::ForceShowScreen(uint8_t scr_id) {
    VDisplayProxy::Instance()->ForceShowScreen(scr_id);
}

void VControlTask::NotifyHmiOn() {
    VDisplayProxy::Instance()->NotifyHmiOn();
}

int VControlTask::GetMainPage() const {
    return VDisplayProxy::Instance()->GetMainPage();
}

int VControlTask::GetCurDisplayPage() const {
    return VDisplayProxy::Instance()->GetCurDisplayPage();
}

bool VControlTask::IsIgdtShown() const {
    return VDisplayProxy::Instance()->IsIgdtShown() != 0;
}

void VControlTask::UpdateBacklight() {
    VDisplayProxy::Instance()->UpdateBacklight();
}

int VControlTask::GetCurrentScreen() const {
    return m_page_query != 0 ? m_page_query->GetCurrentScreen() : 0;
}

int VControlTask::GetBaseScreen() const {
    return m_page_query != 0 ? m_page_query->GetBaseScreen() : 0;
}

bool VControlTask::IsScreenShown(uint8_t scr_id) const {
    return m_page_query != 0 && m_page_query->IsScreenShown(scr_id);
}

bool VControlTask::IsScreenInStack(uint8_t scr_id) const {
    return m_page_query != 0 && m_page_query->IsScreenInStack(scr_id);
}

void VControlTask::ClearStationPs() {
    VAMFMProxy::Instance()->ClearStationPs();
}

void VControlTask::SetAudioRequest(bool active) {
    VAudioProxy::Instance()->SetRequestFlag(active);
}

void VControlTask::SetSecondaryAudioChannel(uint8_t channel) {
    VAudioProxy::Instance()->UpdateSecondaryBand(channel);
}

int VControlTask::GetLastMediaChannel() const {
    return VAudioProxy::Instance()->GetLastMediaChannel();
}

int VControlTask::GetAudioMode() const {
    return VAudioProxy::Instance()->GetAudioMode();
}

void VControlTask::SetAudioMode(int mode) {
    VAudioProxy::Instance()->InsertAudioMode(static_cast<uint8_t>(mode));
}

// VAudioCmdFilter calls this when a region-2 medium is removed.
void VControlTask::SwitchToNoMediaMode(uint8_t channel) {
    VMediaProxy::Instance()->SwitchToNoMediaMode(channel);
}

// Name is ours: forwards to VAudioProxy::IsMediaDeviceAvailable (stock
// filters call 0x00046ffc directly).
bool VControlTask::IsMediaDeviceAvailable(int index) const {
    return VAudioProxy::Instance()->IsMediaDeviceAvailable(index);
}

bool VControlTask::HasScreenEntry(uint8_t scr_id) const {
    return m_page_query != 0 && m_page_query->HasScreenEntry(scr_id);
}

bool VControlTask::IsScreenCovered(uint8_t scr_id) const {
    return m_page_query != 0 && m_page_query->IsScreenCovered(scr_id);
}

// Stock 0x0025cb18 / 0x00262fb4: Car page push-up flag and state snapshots.
int VControlTask::GetCarPageFlag() const {
    return VCarEntryMain::PublishedPushUpFlag();
}

int VControlTask::GetCarPageState() const {
    return VCarEntryMain::PublishedPushUpType();
}

int VControlTask::GetPopPageState(uint8_t pop_id) const {
    return VDisplayProxy::Instance()->GetPopPageState(pop_id);
}

void VControlTask::ForceClosePopPage(uint8_t pop_id) {
    VDisplayProxy::Instance()->ForceClosePage(pop_id);
}

void VControlTask::ResetPopTimer(uint8_t pop_id) {
    VDisplayProxy::Instance()->ResetPopTimer(pop_id);
}

void VControlTask::RemoveMainPage(int audio_src) {
    VDisplayProxy::Instance()->RemoveMainPage(audio_src);
}

bool VControlTask::GetPopupConsumedKey() const {
    return VDisplayProxy::Instance()->GetPopupConsumedKey();
}

void VControlTask::SetPopupConsumedKey(bool consumed) {
    VDisplayProxy::Instance()->SetPopupConsumedKey(consumed);
}

void VControlTask::RemoveHighestPage() {
    emit SigRemoveHighestPage();
}

void VControlTask::RemoveAudioMode(int mode) {
    VAudioProxy::Instance()->RemoveAudioMode(static_cast<uint8_t>(mode));
}

void VControlTask::SetTargetAudioChannel(int channel) {
    VAudioProxy::Instance()->SetTargetPrimaryAudioChannel(channel);
}

int VControlTask::GetPrevAudioMode() const {
    return VAudioProxy::Instance()->GetPrevAudioMode();
}

int VControlTask::GetSecondaryAudioChannel() const {
    return VAudioProxy::Instance()->GetSecondaryAudioChannel();
}

int VControlTask::GetActualAudioChannel() const {
    return VAudioProxy::Instance()->GetActualAudioChannel();
}

void VControlTask::SetActualAudioChannel(int channel) {
    VAudioProxy::Instance()->SetActualAudioChannel(static_cast<uint8_t>(channel));
}

int VControlTask::GetPowerState() const {
    return VPowerProxy::Instance()->GetPowerState();
}

int VControlTask::GetPlatformType() const {
    return VPowerProxy::Instance()->GetPlatformType();
}

bool VControlTask::GetRemoteWakeFlag() const {
    return VPowerProxy::Instance()->GetRemoteWakeFlag() != 0;
}

int VControlTask::GetSdSlotStatus() const {
    return VPowerProxy::Instance()->GetSdSlotStatus();
}

int VControlTask::GetDiscStatus() const {
    return VPowerProxy::Instance()->GetDiscStatus();
}

void VControlTask::SetKeyWakeFlag() {
    VPowerProxy::Instance()->SetKeyWakeFlag();
}

int VControlTask::GetAppConnectSubMode() const {
    return VAppConnectProxy::Instance()->GetSubMode();
}

// TODO(phase3i): VAppConnectProxy 0x003472b4 reads connect_mgr session
// fields (+0x2e..+0x37, +0x35c, +0x364) that are not ported; idle session.
void VControlTask::GetAppleDeviceStatus(uint8_t* a, uint8_t* b, uint8_t* c) const {
    *a = 0;
    *b = 0;
    *c = 0;
}

int VControlTask::GetAppConnectSessionState() const {
    return 0;
}

// TODO(phase3i): VCarPlayProxy 0x0032d4f0 (+0x18).
int VControlTask::GetCarPlayState() const {
    return 0;
}

void VControlTask::ClearMediaData(int mode) {
    VMediaProxy::Instance()->clearMediaData(mode);
}

uint32_t VControlTask::GetMountPopupDevice() const {
    return VMediaProxy::Instance()->GetMountPopupDevice();
}

void VControlTask::SetMountPopupDevice(uint32_t dev) {
    VMediaProxy::Instance()->SetMountPopupDevice(dev);
}

int VControlTask::GetMountDevice() const {
    return VMediaProxy::Instance()->GetMountDevice();
}

void VControlTask::SetMediaErrorType(uint8_t device, uint8_t type) {
    VMediaProxy::Instance()->SetErrorType(device, type);
}

int VControlTask::GetMediaErrorType(uint8_t device) const {
    return VMediaProxy::Instance()->GetErrorType(device);
}

void VControlTask::SetMediaDeviceReady(uint8_t device) {
    VMediaProxy::Instance()->SetDeviceReady(device);
}

void VControlTask::SetMediaErrorCode(uint8_t code) {
    VMediaProxy::Instance()->SetErrorCode(code);
}

uint8_t VControlTask::GetFirstMediaChannel(uint8_t mask) const {
    return MediaFirstAvailableChannel(mask, VMediaProxy::Instance()->ChannelContext());
}

bool VControlTask::IsMediaChannelAvailable(uint8_t ch, uint8_t mask) const {
    return MediaChannelAvailable(ch, mask, VMediaProxy::Instance()->ChannelContext());
}

uint8_t VControlTask::GetNextMediaChannel(uint8_t ch, uint8_t mask) const {
    return MediaNextChannel(ch, mask, VMediaProxy::Instance()->ChannelContext());
}

// DEVIATION: publish QTimer state from the display thread. The hard-key
// filter must not inspect a QTimer or retain a browse page across threads.
void VControlTask::SetBrowsePlayModeTimerActive(bool active) {
    __sync_lock_test_and_set(&m_browse_play_mode_timer_active, active ? 1 : 0);
}

bool VControlTask::IsBrowsePlayModeTimerActive() const {
    return __sync_fetch_and_add(&m_browse_play_mode_timer_active, 0) != 0;
}

bool VControlTask::MediaChannelHasError(uint8_t ch) const {
    return MediaChannelErrorSet(ch, VMediaProxy::Instance()->GetState().error_type);
}

// No origin tag: ours, see the header.
void VControlTask::PostMediaSrcChangeByBrw(int type) {
    emit SigMediaSrcChangeByBrw(type);
}

// 0x000337cc VControlTask::SwitchMediaSource
// Builds {1, 2, {3, code}} (primary channel only) and runs it through the
// audio notify filter's chain.
void VControlTask::SwitchMediaSource(int source) {
    FILTER_MSG msg;
    msg.Reset();
    msg.valid = kFilterCmd;
    msg.type = 2;
    msg.para[0] = 3;
    switch (source) {
    case 1: msg.para[1] = 4; break;
    case 2: msg.para[1] = 5; break;
    case 3: msg.para[1] = 3; break;
    case 4: msg.para[1] = 6; break;
    case 6: msg.para[1] = 0x0b; break;
    case 7: msg.para[1] = 0x0c; break;
    default: break;
    }
    VMediaProxy::Instance()->SetSourceChanged(1);
    VMediaProxy::Instance()->SetHmiPlayMode(1);
    VAudioProxy::Instance()->onSetUnMuteCmd();
    m_audio_notify->DispatchMsg(msg);
}

void VControlTask::QueryTunerInfo() {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->OnGetCurrentInfoOpera();
    amfm->OnGetTunerListOpera();
    amfm->OnGetSeekmodeOpera();
}

int VControlTask::GetTunerBand() const {
    return VAMFMProxy::Instance()->GetTunerBand();
}

int VControlTask::GetTunerState() const {
    return VAMFMProxy::Instance()->GetTunerState();
}

int VControlTask::GetPrevTunerState() const {
    return VAMFMProxy::Instance()->GetPrevTunerState();
}

void VControlTask::TunerScanStop() {
    VAMFMProxy::Instance()->OnScanStopOpera();
}

void VControlTask::PlayKeyBeep() {
    VAudioProxy::Instance()->onSetBeepCmd();
}

bool VControlTask::IsHMIOn() const {
    return VPowerProxy::Instance()->IsHMIOn() == 1;
}

bool VControlTask::IsTempProtect() const {
    return VPowerProxy::Instance()->GetTempProtect() != 0;
}

int VControlTask::GetAuxMode() const {
    return VPowerProxy::Instance()->GetAuxMode();
}

int VControlTask::GetRegionMode() const {
    return VAppConnectProxy::Instance()->GetRegionMode();
}

// TODO(phase3): VAppConnectProxy 0x00347580 (connected device type).
int VControlTask::GetAppDeviceType() const {
    return 0;
}

int VControlTask::GetMediaDeviceFlags() const {
    return VMediaProxy::Instance()->GetDeviceState();
}

int VControlTask::GetMediaDeviceState() const {
    return VMediaProxy::Instance()->GetDeviceState();
}

void VControlTask::HandlePhoneKey() {
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->IsPhoneFunctionAvailable()) {
        ShowPopPage(0x29);
        return;
    }
    const BtState state = bt->GetState();
    if (state.voice_dial) {
        DeactivateBtVoiceDial();
        RemoveAudioMode(9);
    }
    const int mode = GetAudioMode();
    if (state.IncomingCall() && mode != 9 && mode != 0x0e && mode != 0x11) {
        SetAudioMode(state.in_band_ring ? 0x0e : 0x11);
        NotifyHmiOn();
        VPowerProxy::Instance()->SendBtTelephoneStatus(1);
    }
    if (IsScreenShown(0xb9)) ForceClosePopPage(0x2f);
    InsertPage(4);
}

int VControlTask::GetBtCallCount() const {
    return VBTProxy::Instance()->GetCallNum();
}

int VControlTask::GetBtCallState(uint8_t index) const {
    const BtState state = VBTProxy::Instance()->GetState();
    return index < 2 ? state.calls[index].state : 0;
}

void VControlTask::ResetBtAudioCmdComplete() {
    VBTProxy::Instance()->ResetAudioCmdComplete();
}

bool VControlTask::IsBtVoiceDialActive() const {
    return VBTProxy::Instance()->GetState().voice_dial;
}

void VControlTask::DeactivateBtVoiceDial() {
    VBTProxy::Instance()->SendCommand(BtMakeCommand(0x4d));
}

int VControlTask::GetBtA2dpConnectState() const {
    return VBTProxy::Instance()->GetA2dpConnectState();
}

bool VControlTask::IsCurrentMediaSource(uint8_t device) const {
    return VAudioProxy::Instance()->IsCurrentMediaSource(device);
}

// TODO(phase3): VMirrorLinkProxy 0x000dca70.
int VControlTask::GetMirrorLinkState() const {
    return 0;
}

// Stock reads VKeyDriver (0x000aa64c) +0x10.
int VControlTask::GetActiveKeyCode() const {
    const VKeyDriver* keys = VKeyDriver::Instance();
    // DEVIATION: stock dereferences the driver unchecked; main creates it
    // before any key can arrive, so -1 (no key) only covers start-up.
    return keys != 0 ? keys->GetKeyCode() : -1;
}

bool VControlTask::IsMultiHardkeyPermit() const {
    return hmi_wrapper_igdt_get_mutihardkey_permit();
}

bool VControlTask::IsEngineeringModeEnabled() const {
    return VDiagProxy::Instance()->GetDiagETMStatus() == 1;
}

bool VControlTask::IsSafeCodeLocked() const {
    return VDisplayProxy::Instance()->GetSafeCodeLockState() == 1 &&
           VAppConnectProxy::Instance()->GetRegionMode() == 2;
}

void VControlTask::PrepareServiceModeEntry() {
    VServiceData::Instance()->SetDownloadType(0);
}

void VControlTask::FinishServiceModeEntry() {
    VServiceData::Instance()->SetShowPageMode(0);
}

void VControlTask::CloseScreen(uint8_t scr_id) {
    VDisplayProxy::Instance()->RemovePage(scr_id);
}

// 0x00032184 VControlTask::CameraSubsystemNotifyMsg
void VControlTask::CameraSubsystemNotifyMsg(uint8_t rvc) {
    FILTER_MSG msg;
    msg.Reset();
    msg.valid = kFilterNotify;
    msg.type = 3;
    msg.para[0] = 0x0b;
    msg.para[1] = 0x03;
    msg.para[2] = rvc;
    emit SigCameraSubsystemNotifyMsg(msg);
    if (rvc == 0) {
        VPowerProxy* power = VPowerProxy::Instance();
        VDisplayProxy* display = VDisplayProxy::Instance();
        if (power->GetHmiRunFlag() == 0 && !display->ScreenOffEnabled() && power->IsHMIOn() == 0) {
            power->SetHMIOff();
        }
    }
}

// Stock 0x00030c04 (no decompile export): VControlTask::CamerasubsystemNotifySlot.
void VControlTask::CamerasubsystemNotifySlot(FILTER_MSG msg) {
    if (m_camera_notify) {
        m_camera_notify->DispatchMsg(msg);
    }
}

int VControlTask::GetOpsPopupMode() const {
    return VBAPProxy::Instance()->GetOpsPopupMode();
}

bool VControlTask::GetOpsRvcFlag() const {
    return VBAPProxy::Instance()->GetOpsRvcFlag();
}

void VControlTask::SetRvcOnNotify() {
    VAudioProxy::Instance()->onSetRVCOnNotify();
}

void VControlTask::SetRvcOffNotify() {
    VAudioProxy::Instance()->onSetRVCOffNotify();
}

void VControlTask::CheckBacklightAfterCamera() {
    VPowerProxy::Instance()->CheckBacklightAfterCamera();
}

// 0x00035154 VControlTask::StartSafeCodeLockTimer
void VControlTask::StartSafeCodeLockTimer(bool enable) {
    emit SigSafeCodeLockTimerCtl(enable);
}

void VControlTask::SafeCodeLockTimerCtlSlot(bool enable) {
    if (!m_safecode_lock_timer) return;
    if (m_safecode_lock_timer->isActive()) m_safecode_lock_timer->stop();
    if (!enable) return;
    m_safecode_lock_timer->setSingleShot(false);
    m_safecode_lock_timer->start(60000);
}

// 0x000351a8 VControlTask::OnSafeCodeLockTimeout
void VControlTask::OnSafeCodeLockTimeout() {
    VDisplayProxy* display = VDisplayProxy::Instance();
    const uint8_t mins = display->GetSafeCodeLockMinute();
    if (mins < 2) {
        display->SetSafeCodeLockingFlag(false);
        display->SetSafeCodeRemainingAttempt(2);
        display->SetSafeCodeLockMinute(0x3c);
        display->ClosePage(0x70);
    } else {
        display->SetSafeCodeLockMinute(static_cast<uint8_t>(mins - 1u));
    }
    if (VDisplayTask* task = VDisplayTask::Instance()) {
        task->PostDisplayMsg(3);
    }
}

// 0x00035218 VControlTask::StartSafeCodeAssemblyTimer
void VControlTask::StartSafeCodeAssemblyTimer() {
    emit SigSafeCodeAssemblyTimerCtl();
}

void VControlTask::SafeCodeAssemblyTimerCtlSlot() {
    if (!m_safecode_assembly_timer) return;
    if (m_safecode_assembly_timer->isActive()) m_safecode_assembly_timer->stop();
    m_safecode_assembly_timer->setSingleShot(false);
    m_safecode_assembly_timer->start(1800000);
}

// 0x00035260 VControlTask::OnSafeCodeAssemblyTimeout
void VControlTask::OnSafeCodeAssemblyTimeout() {
    if (m_safecode_assembly_timer && m_safecode_assembly_timer->isActive()) {
        m_safecode_assembly_timer->stop();
    }
    VDisplayProxy* display = VDisplayProxy::Instance();
    display->SetSafeCodeUnlockSrc(0xff);
    display->SetSafeCodeLockState(1);
    display->ShowPopPage(0x6f);
}
