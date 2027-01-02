// Stock source: display/vdisplaytask.cpp
#include "display/vdisplaytask.h"

#include <QtCore/QTimer>
#include "control_logic/subsystem/power/vpowerproxy.h"

#include "control_logic/vcontroltask.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/multitouch/vmultitouch.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/vmediabrwpage.h"
#include "display/page/service/vservice_data.h"

namespace {

const int kDisplayTickMs = 20;      // 0x00063488 QTimer::start(20)
const int kTouchScanTimeoutMs = 180000; // 0x00064d6c QTimer::start(180000)
const int kHeadlineTicks = 0x14;    // 0x000649d4 UpdateHeadline(0x14)
const int kTouchMoveIntervalMs = 0x14;  // 0x00065238 SetMoveInterval(0x14)

VDisplayTask* g_displayTask = 0;    // 0x00973fcc

} // namespace

// 0x00063344 VDisplayTask::VDisplayTask
VDisplayTask::VDisplayTask()
    : m_multitouch(0),
      m_wake_touch(false),
      m_backlight_ticks(0),
      m_display_timer(0),
      m_touch_scan_timer(0),
      m_diag_touch_state(1),
      m_eol_touch_check_pending(1) {
    g_displayTask = this;
}

VDisplayTask::~VDisplayTask() {
    if (g_displayTask == this) g_displayTask = 0;
}

// 0x000633a4 VDisplayTask::Instance
VDisplayTask* VDisplayTask::Instance() {
    return g_displayTask;
}

// Must run after VControlTask::Init (the proxies exist, and the igdtTask
// render thread it starts reads VDisplayProxy on its first frame).
// 0x00065238 VDisplayTask::Init
void VDisplayTask::Init() {
    VPageManager::Instance();
    igdtTask::Instance();
    // TODO(phase3): 0x001b0320 instance (camera display).
    m_multitouch = new VMultiTouch();
    m_multitouch->Init();
    m_multitouch->SetMoveInterval(kTouchMoveIntervalMs);
    qRegisterMetaType<DISPLAY_MSG>("DISPLAY_MSG");
    qRegisterMetaType<GFX_MGR02_TOUCH_QDATA>("GFX_MGR02_TOUCH_QDATA");
    // TODO(phase3): VMULTITOUCH_RAW_DATA / HMI_MEDIA_DEVICE, the
    // DisplaySubsystemCmdMsg / WidgetMsg DISPLAY_MSG pairs and the SWDL,
    // MirrorLink, camera and remote-key connections.
    connect(this, SIGNAL(SigInitialize()), this, SLOT(InitializeSlot()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigSubsystemNotifyMsg(DISPLAY_MSG)), this, SLOT(SubsystemNotifyMsgSlot(DISPLAY_MSG)),
            Qt::QueuedConnection);
    connect(this, SIGNAL(SigShowPage(unsigned char)), this, SLOT(OnShowPage(unsigned char)), Qt::QueuedConnection);
    connect(this, SIGNAL(SigForceShowCarSetuppage()), this, SLOT(OnForceShowCarSetupPage()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigForceShowPage(unsigned char)), this, SLOT(OnForceShowPage(unsigned char)),
            Qt::QueuedConnection);
    connect(this, SIGNAL(SigClosePage(unsigned char)), this, SLOT(OnClosePage(unsigned char)), Qt::QueuedConnection);
    connect(this, SIGNAL(SigRemoveAllPage()), this, SLOT(OnRemoveAllPage()), Qt::QueuedConnection);
    connect(VControlTask::Instance(), SIGNAL(SigRemoveHighestPage()), this, SLOT(OnRemoveHighestPage()),
            Qt::QueuedConnection);
    // DEVIATION: stock connects it in 0x000633b4; ours with the others.
    connect(this, SIGNAL(SigMediaPlayPauseNotify()), this, SLOT(SlotMediaPlayPauseNotify()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigVserviceGetInputSWDLProgress(unsigned char)), this,
            SLOT(VserviceGetInputSWDLProgressSlot(unsigned char)), Qt::QueuedConnection);
    connect(this, SIGNAL(SigVserviceSetSWDLProgressFlag()), this,
            SLOT(VserviceSetSWDLProgressFlagSlot()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigVserviceClearSWDLProgressFlag()), this,
            SLOT(VserviceClearSWDLProgressFlagSlot()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigDiagTouchCheck()), this, SLOT(OnDiagTouchCheck()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigDiagAdaptationRefresh()), this, SLOT(OnDiagAdaptationRefresh()), Qt::QueuedConnection);
    connect(this, SIGNAL(SigDiagScreenTransition(unsigned char, bool)), this,
            SLOT(OnDiagScreenTransition(unsigned char, bool)), Qt::QueuedConnection);
    connect(m_multitouch, SIGNAL(SigTouchEvent(VMULTITOUCH_DATA)), this, SLOT(OnTouchEvent(VMULTITOUCH_DATA)),
            Qt::QueuedConnection);
    connect(this, SIGNAL(SigIgdtTouchEvent(uint, GFX_MGR02_TOUCH_QDATA)), this,
            SLOT(OnIgdtTouchEvent(uint, GFX_MGR02_TOUCH_QDATA)));
    connect(VControlTask::Instance(), SIGNAL(SigKeyEventNotify(unsigned char, unsigned char)), this,
            SLOT(SlotKeyEventNotify(unsigned char, unsigned char)));
    // DEVIATION: stock's callback (0x00063298) is a fixed IGDT hook and
    // VDisplayProxy emits this task's signals directly; ours registers both.
    hmi_wrapper_igdt_set_touch_callback(&VDisplayTask::IgdtTouchCallback, this);
    VDisplayProxy::Instance()->SetDisplaySink(this);
    VControlTask::Instance()->SetPageQuery(VPageManager::Instance());
}

// 0x00063584 VDisplayTask::Run
void VDisplayTask::Run() {
    if (m_multitouch) m_multitouch->Run();
    Start();
    LogThread();
    emit SigInitialize();
}

// 0x000633b4 VDisplayTask::InitializeSlot
void VDisplayTask::InitializeSlot() {
    m_display_timer = new QTimer(0);
    m_touch_scan_timer = new QTimer(0);
    connect(m_display_timer, SIGNAL(timeout()), this, SLOT(OnDisplayTimeOut()), Qt::QueuedConnection);
    connect(m_touch_scan_timer, SIGNAL(timeout()), this, SLOT(OnTouchScanTimeOut()), Qt::QueuedConnection);
    // TODO(phase3): the touch-scan, page-status and unsupported-popup timers
    // and the media / MFL / App-Connect / climate / phone-stack connections.
    // TODO(phase3i): the MFL (steering-wheel) key slot 0x000658a4 (moc slot
    // 0x45, keys 0x5b..0x5e / 0x9b..0x9e / 0xdb / 0xdc). Verified in 0x658a4.c
    // to contain no Car logic: it drives Media (0x4f / 0x52), Tuner seek/preset,
    // and App-Connect only. Its key source (VIP 0x83 / 0x8c) belongs to phase 3i.
    m_display_timer->start(kDisplayTickMs);
}

// Runs on the igdtTask render thread under the IGDT lock: only queue.
// 0x00063298 VDisplayTask::IgdtTouchCallback
void VDisplayTask::IgdtTouchCallback(uint32_t tag, const IgdtTouchEvent& ev, void* ctx) {
    VDisplayTask* task = static_cast<VDisplayTask*>(ctx);
    if (!task) return;
    GFX_MGR02_TOUCH_QDATA data = {ev.x, ev.y, ev.type, {0, 0, 0, 0}};
    emit task->SigIgdtTouchEvent(tag, data);
}

// 0x00063bd8 VDisplayTask::PostSubsystemMsg
void VDisplayTask::PostSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (!PackDisplayMsg(grp, sub, data, len, &msg)) return;
    emit SigSubsystemNotifyMsg(msg);
}

// Media twin of PostSubsystemMsg: the same build with type 8.
// 0x00064278 VDisplayTask::PostPssSubsystemMsg
void VDisplayTask::PostPssSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (!PackDisplayMsgType(0x13, grp, sub, data, len, &msg)) return;
    emit SigSubsystemNotifyMsg(msg);
}

// 0x00063e54 VDisplayTask::PostMediaSubsystemMsg
// Name is ours.
void VDisplayTask::PostMediaSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (!PackDisplayMsgType(kDisplayMsgMedia, grp, sub, data, len, &msg)) return;
    emit SigSubsystemNotifyMsg(msg);
}

// 0x000640d0 VDisplayTask::PostBapMsg
void VDisplayTask::PostBapMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (PackDisplayMsgType(kDisplayMsgBap, grp, sub, data, len, &msg)) emit SigSubsystemNotifyMsg(msg);
}

// 0x00066138 VDisplayTask::OnForceShowCarSetupPage
void VDisplayTask::OnForceShowCarSetupPage() {
    if (VPageManager::Instance()->IsScreenShown(0x17)) VDisplayProxy::Instance()->ForceShowScreen(0x17);
}

// 0x00063830 VDisplayTask::PostVersionMsg
// DEVIATION: only forward version replies, sharing the sender with BAP.
void VDisplayTask::PostVersionMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (PackDisplayMsgType(grp == 0x0c ? kDisplayMsgPower : kDisplayMsgBap, grp, sub, data, len, &msg))
        emit SigSubsystemNotifyMsg(msg);
}

void VDisplayTask::PostPowerMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (PackDisplayMsgType(kDisplayMsgPower, grp, sub, data, len, &msg))
        emit SigSubsystemNotifyMsg(msg);
}

// 0x00063b04 VDisplayTask::PostCalendarMsg
void VDisplayTask::PostCalendarMsg(const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (PackDisplayMsgType(13, 0x70, 1, data, len, &msg)) emit SigSubsystemNotifyMsg(msg);
}

// 0x00065454 VDisplayTask::PostLanguageMsg
// DEVIATION: inline the display proxy forwarder at 0x000500b8.
void VDisplayTask::PostLanguageMsg(uint8_t lang) {
    DISPLAY_MSG msg;
    if (PackDisplayMsgType(0x0e, 1, lang, &lang, 0, &msg)) emit SigSubsystemNotifyMsg(msg);
}

// 0x000500b8 VDisplayTask::PostDisplayMsg
void VDisplayTask::PostDisplayMsg(uint8_t sub_code) {
    DISPLAY_MSG msg;
    if (PackDisplayMsgType(kDisplayMsgDisplay, sub_code, 0, &sub_code, 0, &msg)) emit SigSubsystemNotifyMsg(msg);
}

// 0x003af898 VDisplayTask::PostAudioSubsystemMsg
void VDisplayTask::PostAudioSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (PackDisplayMsgType(kDisplayMsgAudio, grp, sub, data, len, &msg))
        emit SigSubsystemNotifyMsg(msg);
}

// 0x00063f28 VDisplayTask::PostBtSubsystemMsg
void VDisplayTask::PostBtSubsystemMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (!PackDisplayMsgType(kDisplayMsgBt, grp, sub, data, len, &msg)) return;
    emit SigSubsystemNotifyMsg(msg);
}

// 0x0006395c VDisplayTask::PostServiceMsg
void VDisplayTask::PostServiceMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    DISPLAY_MSG msg;
    if (!PackDisplayMsgType(kDisplayMsgService, grp, sub, data, len, &msg)) return;
    emit SigSubsystemNotifyMsg(msg);
}

// 0x003afc30 VDisplayTask::NotifySwdlProgress
void VDisplayTask::NotifySwdlProgress(uint8_t progress) {
    emit SigVserviceGetInputSWDLProgress(progress);
}

// 0x003afc68 VDisplayTask::NotifySwdlSetProgressFlag
void VDisplayTask::NotifySwdlSetProgressFlag() {
    emit SigVserviceSetSWDLProgressFlag();
}

// 0x003afc7c VDisplayTask::NotifySwdlClearProgressFlag
void VDisplayTask::NotifySwdlClearProgressFlag() {
    emit SigVserviceClearSWDLProgressFlag();
}

void VDisplayTask::PostDiagTouchCheck() {
    emit SigDiagTouchCheck();
}

void VDisplayTask::PostDiagAdaptationRefresh() {
    emit SigDiagAdaptationRefresh();
}

void VDisplayTask::PostDiagScreenTransition(uint8_t scr_id, bool show) {
    emit SigDiagScreenTransition(scr_id, show);
}

void VDisplayTask::VserviceGetInputSWDLProgressSlot(unsigned char progress) {
    VServiceData::Instance()->GetInputSWDLProgress(progress);
}

void VDisplayTask::VserviceSetSWDLProgressFlagSlot() {
    VServiceData::Instance()->SetSWDLProgressFlag();
}

void VDisplayTask::VserviceClearSWDLProgressFlagSlot() {
    VServiceData::Instance()->ClearSWDLProgressFlag();
}

// 0x00064cf0 VDisplayTask::OnDiagTouchCheck
void VDisplayTask::OnDiagTouchCheck() {
    if (!m_touch_scan_timer) return;
    const uint8_t platform = VPowerProxy::Instance()->GetPlatformType();
    DiagTouchTimerAction action = kDiagTouchTimerNone;
    uint8_t msg[8] = {};
    const bool send = StepDiagTouchCheck(
        platform, m_diag_touch_state, m_touch_scan_timer->isActive(), &action, msg);
    if (action == kDiagTouchTimerStart) {
        m_touch_scan_timer->start(kTouchScanTimeoutMs);
    } else if (action == kDiagTouchTimerStop) {
        m_touch_scan_timer->stop();
    }
    if (send && VPowerProxy::Instance()->GetPlatformType() == 2) {
        VDiagProxy::Instance()->OnResponesToDIAG(msg, sizeof(msg));
    }
}

void VDisplayTask::OnTouchScanTimeOut() {
    OnDiagTouchCheck();
}

void VDisplayTask::OnDiagAdaptationRefresh() {
    VPageManager* pm = VPageManager::Instance();
    if (!pm) return;
    if (pm->IsScreenShown(0x17)) VDisplayProxy::Instance()->ForceShowScreen(0x17);
    if (pm->IsScreenShown(0xee)) VDisplayProxy::Instance()->ForceShowScreen(0xee);
}

void VDisplayTask::OnDiagScreenTransition(unsigned char scr_id, bool show) {
    VPageManager* pm = VPageManager::Instance();
    if (!pm) return;
    if (show) pm->ForceShowPage(scr_id);
    else pm->ClosePage(scr_id);
}

// 0x00064d74 VDisplayTask::SubsystemNotifyMsgSlot
void VDisplayTask::SubsystemNotifyMsgSlot(DISPLAY_MSG msg) {
    if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x06) {
        if (VPowerProxy::Instance()->GetPlatformType() != 0 &&
            __sync_bool_compare_and_swap(&m_eol_touch_check_pending, 1, 0)) {
            OnDiagTouchCheck();
        }
    }
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) && msg.len > 2) {
        VDisplayProxy* display = VDisplayProxy::Instance();
        VPageManager* pm = VPageManager::Instance();
        if (msg.sub == 0x44) {
            if (msg.data[0] != 0) {
                if (!pm->FindPage(0x6c)) display->PushPage(0x6c);
            } else {
                const int region = VAppConnectProxy::Instance()->GetRegionMode();
                const bool vr_avail = VBTProxy::Instance()->IsVoiceAvailable();
                if ((region == 1 || region == 2) && vr_avail && !pm->FindPage(0x6c)) {
                    display->ShowPopPage(0xa7);
                } else if (pm->FindPage(0x6c)) {
                    display->RemovePage(0x6c);
                }
            }
        } else if ((msg.sub == 8 || msg.sub == 0x15) &&
                   !VBTProxy::Instance()->GetState().voice_dial && pm->FindPage(0x6c)) {
            display->RemovePage(0x6c);
        }
    }
    VPageManager::Instance()->DispatchMsg(msg);
}

// 0x0006497c VDisplayTask::OnShowPage
void VDisplayTask::OnShowPage(unsigned char scr_id) {
    VPageManager::Instance()->ShowPage(scr_id);
}

// 0x00064994 VDisplayTask::OnForceShowPage
void VDisplayTask::OnForceShowPage(unsigned char scr_id) {
    VPageManager::Instance()->ForceShowPage(scr_id);
}

// 0x000649ac VDisplayTask::OnClosePage
void VDisplayTask::OnClosePage(unsigned char scr_id) {
    VPageManager::Instance()->ClosePage(scr_id);
}

// 0x000649c4 VDisplayTask::OnRemoveAllPage
void VDisplayTask::OnRemoveAllPage() {
    VPageManager::Instance()->RemoveAllPage();
}

void VDisplayTask::OnRemoveHighestPage() {
    VPageManager::Instance()->RemoveHighestPriorityPage();
}

// 0x00051710 VDisplayProxy::ScheduleBacklight
// DEVIATION: write the countdown on its owning display task.
void VDisplayTask::ScheduleBacklight(int delayMs) {
    __sync_lock_test_and_set(&m_backlight_ticks, (delayMs + kDisplayTickMs - 1) / kDisplayTickMs);
}

// 0x000649d4 VDisplayTask::OnDisplayTimeOut
void VDisplayTask::OnDisplayTimeOut() {
    VPageManager::Instance()->UpdateHeadline(kHeadlineTicks);
    const int ticks = __sync_fetch_and_add(&m_backlight_ticks, 0);
    if (ticks > 0 && __sync_bool_compare_and_swap(&m_backlight_ticks, ticks, ticks - 1) && ticks == 1)
        VDisplayProxy::Instance()->UpdateBacklight();
}

// Single-finger touch (gesture 0) to the IGDT touch queue: state 1 press,
// 2 release, 3 move become raw types 3, 5 and 4.
// 0x00065308 VDisplayTask::OnTouchEvent
void VDisplayTask::OnTouchEvent(VMULTITOUCH_DATA data) {
    if (data.gesture != 0) return;
    // The power gate in 0x612d4 consumes the first press while the display sleeps.
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (data.state[0] == 1) m_wake_touch = display->ScreenOffEnabled() && !VPowerProxy::Instance()->IsHMIOn();
    if (m_wake_touch) {
        if (data.state[0] != 3) display->UpdateBacklight();
        if (data.state[0] == 2) {
            m_wake_touch = false;
            ScheduleBacklight(300);
        }
        return;
    }
    if (display->ScreenOffEnabled()) {
        // A release outside a control has no IGDT callback. Rearm its idle timer here.
        if (data.state[0] == 2) ScheduleBacklight(300);
        else display->ClearBacklightTimer();
    }
    if (data.state[0] == 1) {
        hmi_wrapper_igdt_touch_event(data.x[0], data.y[0], 3);
    } else if (data.state[0] == 2) {
        hmi_wrapper_igdt_touch_event(data.x[0], data.y[0], 5);
    } else if (data.state[0] == 3) {
        hmi_wrapper_igdt_touch_event(data.x[0], data.y[0], 4);
    }
    if (UpdateDiagTouchState(data.gesture, data.count, data.state, &m_diag_touch_state)) {
        OnDiagTouchCheck();
    }
}

// 0x00065524 VDisplayTask::OnIgdtTouchEvent
void VDisplayTask::OnIgdtTouchEvent(uint tag, GFX_MGR02_TOUCH_QDATA data) {
    const IgdtTouchEvent ev = {data.x, data.y, data.type};
    // Stock IGDT touch callbacks 0x00330e3c and 0x0036dbbc play a tone
    // on press. The dialer keypad applies its own in-call suppression.
    if (ev.type == IGDT_TOUCH_PRESS) {
        const int screen = VPageManager::Instance()->GetCurrentScreen();
        const bool drag = tag == 0x40102d2e || tag == 0x1000fc5 ||
                          tag == 0x40102d40 || tag == 0x40102d4a || tag == 0x40102d54;
        if (!drag && screen != 0x06 && screen != 0xf5) {
            VAudioProxy::Instance()->onSetClickCmd();
            // STOCK-QUIRK: duplicate feedback on Volume Setup and Sound Back
            // (both the screen callback and the button handle the press).
            if (screen == 0xfe || (screen == 0xe6 && tag == 0x40102667))
                VAudioProxy::Instance()->onSetClickCmd();
        }
    }
    const bool screenOff = VDisplayProxy::Instance()->ScreenOffEnabled();
    // Keep press feedback ahead of release even when both raw events arrived
    // before the renderer dispatched the press.
    if (ev.type == IGDT_TOUCH_RELEASE && screenOff) {
        ScheduleBacklight(0);
        VDisplayProxy::Instance()->UpdateBacklight();
    }
    VPageManager::Instance()->OnIgdtTouchEvent(tag, ev);
    if (ev.type == IGDT_TOUCH_RELEASE && screenOff && !VDisplayProxy::Instance()->ScreenOffEnabled())
        VPowerProxy::Instance()->RestoreBacklight();
    if (ev.type == IGDT_TOUCH_RELEASE && VDisplayProxy::Instance()->ScreenOffEnabled())
        ScheduleBacklight(300);
}

// No origin tag: ours, the emit of stock signal stub 0x003afc90.
void VDisplayTask::NotifyMediaPlayPause() {
    emit SigMediaPlayPauseNotify();
}

// 0x000657ec VDisplayTask::SlotMediaPlayPauseNotify
void VDisplayTask::SlotMediaPlayPauseNotify() {
    VMediaBrwPage* page = dynamic_cast<VMediaBrwPage*>(VPageManager::Instance()->FindPage(0x4f));
    if (!page) return;
    page->RefreshForPlayPause();
}

// 0x000657dc VDisplayTask::SlotKeyEventNotify
void VDisplayTask::SlotKeyEventNotify(unsigned char key, unsigned char state) {
    hmi_wrapper_igdt_post_button_event(key, state);
}
