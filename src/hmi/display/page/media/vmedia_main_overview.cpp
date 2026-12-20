// Stock source: display/page/media/vmedia_main_overview.cpp
#include "display/page/media/vmedia_main_overview.h"

#include <QtCore/QMetaType>
#include <QtCore/QTimer>
#include <stdio.h>
#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/vcontroltask.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vloadingctrl.h"
#include "display/controls/controlparts/vlpushupctrl.h"
#include "display/controls/controlparts/vmultitextctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/display_msg.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_format.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::ButtonBackground;
using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemBase;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Slider;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VlpushupCtrl;
using STDPlusLogicalControlLibrary::VMultiTextCtrl;
using STDPlusLogicalControlLibrary::VSelectButtonCtrl;

namespace {

const char kFile[] = "display/page/media/vmedia_main_overview.cpp";
const uint8_t kScreen = 0x52;
const uint8_t kScrMediaBrowse = 0x4f;
const uint8_t kScrMediaBtSelection = 0x50;
const uint8_t kScrMediaSetup = 0x53;
const uint8_t kPopRestricted = 0xa4;

// Audio channels (VAudioProxy::GetActualAudioChannel).
const int kChCd = 3;
const int kChAux = 4;
const int kChUsb = 5;
const int kChIpod = 6;
const int kChSd = 7;
const int kChBt = 8;

// VAudioProxy::IsMediaDeviceAvailable / SetAudioMediaChannelForMediaPage
// device indices.
const int kDevIpod = 1;
const int kDevUsb = 2;
const int kDevSd = 3;
const int kDevAux = 4;
const int kDevBt = 5;

// m_disabled bits.
const uint32_t kDisBrowse = 0x10;
const uint32_t kDisPrev = 0x20;
const uint32_t kDisPlay = 0x40;
const uint32_t kDisNext = 0x80;

// IGDT nodes.
const uint32_t kBranchMute = 0x1000000;        // headline mute icon
const uint32_t kBranchInfo = 0x100074d;        // info area: 10 empty, 0xc track text, 4 loading
const uint32_t kBranchTimes = 0x100074e;       // time texts shown
const uint32_t kBranchProgress = 0x1000753;    // progress bar shown
const uint32_t kBranchPlaying = 0x1000754;     // remaining time / play state
const uint32_t kStateSourceIcon = 0x3000c5e;   // big source icon
const uint32_t kGroupProgressFg = 0x4010158f;  // progress foreground clip
const uint32_t kNodeRemaining = 0x41000052;
const unsigned kTextSourceHint = 0x46c;
const unsigned kTextNoSource1 = 0x46d;
const unsigned kTextNoSource2 = 0x46e;
const unsigned kTextBt1 = 0x475;
const unsigned kTextBt2 = 0x476;
const unsigned kTextArtist = 0x477;
const unsigned kTextAlbum = 0x478;
const unsigned kTextElapsed = 0x47b;
const unsigned kTextRemaining = 0x47c;

// String ids.
const uint32_t kStrSource = 0xd033;
const uint32_t kStrSelection = 0xcffc;
const uint32_t kStrPrevious = 0xcfd7;
const uint32_t kStrPlay = 0xcfaa;
const uint32_t kStrPause = 0xcf8f;
const uint32_t kStrNext = 0xcf68;
const uint32_t kStrSetup = 0xd024;
const uint32_t kStrSdCard = 0xd9b8;
const uint32_t kStrBtAudio = 0xd9e6;
const uint32_t kStrUsb = 0xe4;
const uint32_t kStrAux = 0xdc;
const uint32_t kStrNoSource = 0xd053;
const uint32_t kStrNoSourceHint = 0xd0a9;
const uint32_t kStrSourceHint = 0xcf03;
const uint32_t kStrBtNotConnected1 = 0xcc82;
const uint32_t kStrBtNotConnected2 = 0xccc5;
const uint32_t kStrRegion2NoDevice = 0x1dc18;

// Region tints (VAppConnectProxy region 2: by platform; else amber).
const uint32_t kTintDefault = 0xffe6be00;
const uint32_t kTintRegion2 = 0xff1e5aff;
const uint32_t kTintRegion2Platform1 = 0xffc00010;
const uint32_t kTintTags1[] = {0x42103264, 0x42103265, 0x42103266, 0x42103267, 0x42103268,
                               0x42103269, 0x4210326a, 0x4210326b, 0x4210326c, 0x4210326d,
                               0x4210326e, 0x4210326f, 0x4210328c, 0x4210328e, 0x421032b0};
const uint32_t kTintTags2[] = {0x421032ba, 0x421032bb, 0x421032b7, 0x421032b8, 0x421032b9};
const uint32_t kTintTags3[] = {0x421032c5, 0x421032c6, 0x421032c7};

// Push-up rows (StaticList index).
const int kPushUpRowBt = 2;
const int kPushUpRowAux = 3;

const int kTimerMs = 500;
const int kLoadingTicks = 6;

uint8_t g_pushupShown = 0;   // 0x00973fd0: push-up wanted (SlotPeriodicRefreshTimerOut syncs it)
int g_prevChannel = 0;       // 0x00975f84: Refresh's last channel

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

int ActualChannel() {
    return VAudioProxy::Instance()->GetActualAudioChannel();
}

const char* IpodLiveText() {
    return VDisplayProxy::Instance()->GetLanguage() == 1 ? "实时" : "LIVE";
}

bool IsRegion2() {
    return VAppConnectProxy::Instance()->GetRegionMode() == 2;
}

// Region 2 on the lowline platform: no AUX row and no third divider.
bool IsRegion2Lowline() {
    return IsRegion2() && VPowerProxy::Instance()->GetPlatformType() == 2;
}

uint32_t RegionTint() {
    if (!IsRegion2()) return kTintDefault;
    return VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
}

void SetTint(const uint32_t* tags, size_t n) {
    const uint32_t tint = RegionTint();
    for (size_t i = 0; i < n; ++i) hmi_wrapper_igdt_set_color(tags[i], tint);
}

// The separate VIP eCall mute gate raises popup slot 0xa4.
bool IsPowerRestricted() {
    return VPowerProxy::Instance()->GetECallMuteStatus();
}

bool MediaTransportBlockedByCall() {
    const uint8_t mode = VAudioProxy::Instance()->GetAudioMode();
    if (mode != 9 && mode != 0x0e && mode != 0x11) return false;
    VDisplayProxy::Instance()->ShowPopPage(0x1c);
    return true;
}

void SendBtTransport(uint8_t sub) {
    if (!VBTProxy::Instance()->SendCommand(BtMakeCommand(sub))) return;
    VAudioProxy* audio = VAudioProxy::Instance();
    if (!IsPowerRestricted() && audio->GetHmiMute() == 1) audio->onSetUnMuteCmd();
}

// The iPod in play status '0' (VMediaProxy +0x10): most controls disabled.
bool IsIpodStatus0() {
    return ActualChannel() == kChIpod && VMediaProxy::Instance()->GetPlayMode() == '0';
}

bool IsBtAudioOffered() {
    return VBTProxy::Instance()->IsBtFunctionAvailable();
}

ButtonBackground* AsBackground(CompositeBackground* bg) {
    return bg;
}

void SetGlow(IgdtButton* button, uint32_t l, uint32_t c, uint32_t r) {
    IgdtTextItem* text = button->GetTextItem(0);
    if (text) text->SetGlowIds(l, c, r);
}

void SetControlBarGlow(IgdtButton* button) {
    SetGlow(button, 0x4210022f, 0x42100230, 0x42100231);
}

void SetPushUpGlow(IgdtButton* button) {
    SetGlow(button, 0x421002c0, 0x421002c1, 0x421002c2);
}

void SetState(IgdtButton* button, int state, const char* what, int line) {
    if (!button) {
        LogNull(what, "VMediaMainOverview", line);
        return;
    }
    button->SetState(state);
}

void CopyText(char* dst, const uint8_t* src, size_t len) {
    // The page buffers are 400 bytes; the daemon sends at most 256.
    memset(dst, 0, 400);
    if (len > 399) len = 399;
    memcpy(dst, src, len);
}

} // namespace

// 0x00074a94 VMediaMainOverview::VMediaMainOverview
VMediaMainOverview::VMediaMainOverview()
    : m_pushup(0),
      m_ff_held(0),
      m_rw_held(0),
      m_play_state(1),
      m_playback_started(0),
      m_seeking(0),
      m_avail_ipod(0),
      m_avail_usb(0),
      m_avail_sd(0),
      m_avail_aux(0),
      m_pushup_updated(0),
      m_bt_ready(0),
      m_next_pressed(0),
      m_disabled(0),
      m_mute_status(1),
      m_progress_w(0),
      m_channel(0),
      m_seek_ballache(0),
      m_pushup_shown(0),
      m_prev_progress(0),
      m_prev_progress_valid(0),
      m_started(0),
      m_holding(0),
      m_skip_click(0),
      m_loading_countdown(0),
      m_ipod_pending(0),
      m_indicator_btn(0),
      m_slider(0),
      m_progress_btn(0),
      m_progress_fg(0),
      m_source(0),
      m_brwlist(0),
      m_pre(0),
      m_plpa(0),
      m_next(0),
      m_setup(0),
      m_pu_sd(0),
      m_pu_usb_ipod(0),
      m_pu_bt(0),
      m_pu_aux(0),
      m_repeat(0),
      m_mix(0),
      m_loading(0),
      m_title(0),
      m_indicator_w(0),
      m_refresh_timer(0),
      m_periodic_timer(0),
      m_seek_blocked(0),
      m_bt_skip(0),
      m_ipod_next(0),
      m_flag11cb(0),
      m_ipod_seek_lock(0),
      m_ipod_browse_lock(0),
      m_track_text_pending(0),
      m_popup_paused(0),
      m_paused_under_popup(0) {
    VMediaMainOverview* page = this;
    memset(&m_data, 0, sizeof(m_data));
    m_loading = new VLoadingCtrl(0xc, 1000, 0x40101582, 0x3000c45);
    SetTint(kTintTags1, sizeof(kTintTags1) / sizeof(kTintTags1[0]));
    qRegisterMetaType<int32_t>("int32_t");

    // Progress bar (touch strip) and its indicator knob.
    m_progress_btn = new IgdtButton(0x80, 0x15c, 0x209, 0x1a, 0x41000053, 0, 0x41000053, 0, 0, 0, 0, 0x41000053);
    m_indicator_btn = new IgdtButton(0x80, 0x14a, 0x27, 0x34, 0x41000054, 0, 0x41000054, 0x1000756, 0, 0, 0,
                                     0x41000054);
    SetTint(kTintTags2, sizeof(kTintTags2) / sizeof(kTintTags2[0]));
    m_slider = new Slider(m_indicator_btn, m_indicator_btn->GetTouchId(), 0x80, 0x14a, 0x209, 0);
    m_slider->SetLocked(false);
    m_indicator_w = 0;
    m_progress_fg = ControlCreator::CreateComposite(page, kScreen, kGroupProgressFg, 0xc, 0x160, 0x21e, 0xf, 1);
    if (!m_progress_fg) LogNull("m_progressbar_fg", "VMediaMainOverview", 0x40e);
    page->AddChild(m_slider);
    m_slider->SetRange(0x80, 0x14a, 0x209, 0);
    connect(m_slider, SIGNAL(SigSliding(Item*, int32_t, int32_t)), page,
            SLOT(OnIndicatorSlider(Item*, int32_t, int32_t)));
    connect(m_slider, SIGNAL(SigStartSliding(Item*, int32_t, int32_t)), page,
            SLOT(OnIndicatorStartSlider(Item*, int32_t, int32_t)));
    connect(m_slider, SIGNAL(SigEndSliding(Item*, int32_t, int32_t)), page,
            SLOT(OnIndicatorendSlider(Item*, int32_t, int32_t)));
    page->AddChild(m_progress_btn);
    connect(m_progress_btn, SIGNAL(SigPress(Item*, int32_t, int32_t)), page,
            SLOT(OnProgressbarPress(Item*, int32_t, int32_t)));
    connect(m_progress_btn, SIGNAL(SigMove(Item*, int32_t, int32_t)), page,
            SLOT(OnProgressbarMove(Item*, int32_t, int32_t)));
    connect(m_progress_btn, SIGNAL(SigRelease(Item*, int32_t, int32_t, int32_t)), page,
            SLOT(OnProgressbarRelease(Item*, int32_t, int32_t)));

    // Control bar.
    ControlCreator::CreateComposite(page, kScreen, 0x40101591, 0, 0x182, 800, 0x5e, 1);
    ControlCreator::CreateCompositeBackground(page, kScreen, 0x40101590, 0, 0x182, 800, 0x5e, 3);
    SetTint(kTintTags3, sizeof(kTintTags3) / sizeof(kTintTags3[0]));

    m_source = ControlCreator::CreateSelectButton(page, kScreen, 0x40101592, 0, 0x18c, 0x84, 0x54, 3);
    if (!m_source) {
        LogNull("m_ctrl_src", "VMediaMainOverview", 0x431);
    } else {
        SetControlBarGlow(m_source);
        m_source->SetText(0, kStrSource);
        connect(m_source, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnSourceClicked(Item*, int32_t, int32_t)));
    }
    m_brwlist = ControlCreator::CreateButton(page, kScreen, 0x40101595, 0x84, 0x18c, 0x79, 0x54, 3);
    if (!m_brwlist) {
        LogNull("m_ctrl_brw", "VMediaMainOverview", 0x43d);
    } else {
        SetControlBarGlow(m_brwlist);
        m_brwlist->SetText(0, kStrSelection);
        connect(m_brwlist, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnBrwlistClicked(Item*, int32_t, int32_t)));
    }
    m_pre = ControlCreator::CreateButton(page, kScreen, 0x40101597, 0xfd, 0x18c, 0x79, 0x54, 3);
    if (!m_pre) {
        LogNull("m_ctrl_pre", "VMediaMainOverview", 0x449);
    } else {
        SetControlBarGlow(m_pre);
        m_pre->SetText(0, kStrPrevious);
        connect(m_pre, SIGNAL(SigLeave(Item*, int32_t, int32_t)), page, SLOT(OnPreLeave(Item*, int32_t, int32_t)));
        connect(m_pre, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPreClicked(Item*, int32_t, int32_t)));
        connect(m_pre, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPlaypreClicked(Item*, int32_t, int32_t)));
        connect(m_pre, SIGNAL(SigLongPress(Item*, int32_t, int32_t)), page, SLOT(OnPreHold(Item*, int32_t, int32_t)));
    }
    {
        CompositeBackground* bg =
            ControlCreator::CreateCompositeBackground(page, kScreen, 0x4010159b, 0x176, 0x18c, 0x79, 0x54, 3);
        IgdtTextItem* text = ControlCreator::CreateTextItem(page, kScreen, 0x4010159c);
        const uint32_t status[VSelectButtonCtrl::kStatusCount] = {0x3000c86, 0x3000c87, 0x3000c88, 0};
        m_plpa = new VSelectButtonCtrl(0x176, 0x18c, 0x79, 0x54, 0x40101599, 0x100075d, 0x4010159a, 0x100075e,
                                       AsBackground(bg), text, 0, 0x40101599, status, 0);
        SetControlBarGlow(m_plpa);
        m_plpa->SetText(0, kStrPlay);
        page->AddChild(m_plpa);
        connect(m_plpa, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPauseClicked(Item*, int32_t, int32_t)));
    }
    m_next = ControlCreator::CreateButton(page, kScreen, 0x4010159d, 0x1ef, 0x18c, 0x79, 0x54, 3);
    if (!m_next) {
        LogNull("m_ctrl_next", "VMediaMainOverview", 0x46b);
    } else {
        SetControlBarGlow(m_next);
        m_next->SetText(0, kStrNext);
        connect(m_next, SIGNAL(SigLeave(Item*, int32_t, int32_t)), page, SLOT(OnNextLeave(Item*, int32_t, int32_t)));
        connect(m_next, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnNextClicked(Item*, int32_t, int32_t)));
        connect(m_next, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPlaynextClicked(Item*, int32_t, int32_t)));
        connect(m_next, SIGNAL(SigLongPress(Item*, int32_t, int32_t)), page,
                SLOT(OnNextHold(Item*, int32_t, int32_t)));
    }
    m_setup = ControlCreator::CreateButton(page, kScreen, 0x4010159f, 0x268, 0x18c, 0xb8, 0x54, 3);
    if (!m_setup) {
        LogNull("m_ctrl_setup", "VMediaMainOverview", 0x479);
    } else {
        SetControlBarGlow(m_setup);
        m_setup->SetText(0, kStrSetup);
        m_setup->SetState(0);
        connect(m_setup, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnSetupClicked(Item*, int32_t, int32_t)));
    }

    // Source push-up: background, dividers, four rows.
    CompositeItem* pushup_bg = ControlCreator::CreateComposite(page, kScreen, 0x401015a2, 5, 0x8e, 0x12d, 0x109, 3);
    if (!pushup_bg) {
        LogNull("pushup_bg", "VMediaMainOverview", 0x486);
    } else {
        pushup_bg->SetSize(0x12d, 0x109);
    }
    ControlCreator::CreateComposite(page, kScreen, 0x401015a9, 0x15, 0xd3, 0x10d, 3, 1);
    ControlCreator::CreateComposite(page, kScreen, 0x401015ac, 0x15, 0x110, 0x10d, 3, 1);
    if (!IsRegion2Lowline()) ControlCreator::CreateComposite(page, kScreen, 0x401015af, 0x15, 0x14d, 0x10d, 3, 1);
    m_pu_sd = ControlCreator::CreateButton(page, kScreen, 0x401015a4, 0x10, 0x99, 0x117, 0x3d, 0);
    if (!m_pu_sd) {
        LogNull("m_pu_sd", "VMediaMainOverview", 0x497);
    } else {
        SetPushUpGlow(m_pu_sd);
        connect(m_pu_sd, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPuSdClicked(Item*, int32_t, int32_t)));
    }
    m_pu_bt = ControlCreator::CreateButton(page, kScreen, 0x401015aa, 0x10, 0x113, 0x117, 0x3d, 0);
    if (!m_pu_bt) {
        LogNull("m_pu_bt", "VMediaMainOverview", 0x4a2);
    } else {
        SetPushUpGlow(m_pu_bt);
        connect(m_pu_bt, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPuBtClicked(Item*, int32_t, int32_t)));
    }
    m_pu_aux = ControlCreator::CreateButton(page, kScreen, 0x401015ad, 0x10, 0x150, 0x117, 0x3d, 0);
    if (!m_pu_aux) {
        LogNull("m_pu_aux", "VMediaMainOverview", 0x4ad);
    } else {
        SetPushUpGlow(m_pu_aux);
        connect(m_pu_aux, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPuAuxClicked(Item*, int32_t, int32_t)));
    }
    const bool no_aux = IsRegion2Lowline() || VAppConnectProxy::Instance()->GetSubMode() == 1;
    // STOCK-QUIRK: stock hides the AUX row without a NULL check.
    if (no_aux && m_pu_aux) m_pu_aux->SetVisibility(false);
    m_pu_usb_ipod = ControlCreator::CreateSelectButton(page, kScreen, 0x401015a6, 0x10, 0xd6, 0x117, 0x3d, 0);
    if (!m_pu_usb_ipod) {
        LogNull("m_pu_usb_ipod", "VMediaMainOverview", 0x4be);
    } else {
        SetPushUpGlow(m_pu_usb_ipod);
        connect(m_pu_usb_ipod, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnPuUsbIpodClicked(Item*, int32_t, int32_t)));
    }
    ItemContainer rows;
    rows.push_back(m_pu_sd);
    rows.push_back(m_pu_usb_ipod);
    rows.push_back(m_pu_bt);
    rows.push_back(m_pu_aux);
    StaticList* pushup_list = new StaticList(0x10, 0x99, 0x117, 0xf4, rows, 0, 0x401015a3, 0, 0x3d, 0);
    m_pushup = new VlpushupCtrl(0x1000763, 0x401015a1, pushup_bg, pushup_list);
    page->AddChild(m_pushup);
    if (no_aux) m_pushup->SetItemShown(kPushUpRowAux, false);

    // Repeat / mix buttons.
    {
        CompositeBackground* bg =
            ControlCreator::CreateCompositeBackground(page, kScreen, 0x40101589, 0x19, 0x111, 0x4b, 0x36, 3);
        const uint32_t status[VSelectButtonCtrl::kStatusCount] = {0x3000c4f, 0x3000c50, 0x3000c4f, 0};
        m_repeat = new VSelectButtonCtrl(0x19, 0x111, 0x4b, 0x36, 0x40101587, 0x100074f, 0x40101588, 0x1000750,
                                         AsBackground(bg), static_cast<IgdtTextItem*>(0), 0, 0, status, 0);
        page->AddChild(m_repeat);
        connect(m_repeat, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnRepeatClicked(Item*, int32_t, int32_t)));
    }
    {
        CompositeBackground* bg =
            ControlCreator::CreateCompositeBackground(page, kScreen, 0x4010158c, 0x60, 0x111, 0x4b, 0x36, 3);
        const uint32_t status[VSelectButtonCtrl::kStatusCount] = {0x3000c5b, 0x3000c5c, 0x3000c5d, 0};
        m_mix = new VSelectButtonCtrl(0x60, 0x111, 0x4b, 0x36, 0x4010158a, 0x1000751, 0x4010158b, 0x1000752,
                                      AsBackground(bg), static_cast<IgdtTextItem*>(0), 0, 0, status, 0);
        page->AddChild(m_mix);
        connect(m_mix, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                SLOT(OnMixClicked(Item*, int32_t, int32_t)));
    }
    hmi_wrapper_igdt_set_text_id(kTextSourceHint, kStrSourceHint);

    m_refresh_timer = new QTimer(page);
    connect(m_refresh_timer, SIGNAL(timeout()), page, SLOT(OnRefreshScreen()));
    m_title = ControlCreator::CreateMultiText(page, kScreen, 0x40101586);
    // The periodic timer has no parent; the destructor deletes it.
    m_periodic_timer = new QTimer(0);
    connect(m_periodic_timer, SIGNAL(timeout()), page, SLOT(SlotPeriodicRefreshTimerOut()));
    // DEVIATION: stock clears its two static track caches (0x00974fb0,
    // 0x00973fdc) here; ours keeps no caches (see OnReceiveMsg).
    m_track_text_pending = 0;
    hmi_wrapper_igdt_set_state(kStateSourceIcon, 2);
    connect(VControlTask::Instance(), SIGNAL(SigUpdatePushup()), page, SLOT(updatePushup()));
}

// 0x00066498 VMediaMainOverview::~VMediaMainOverview
VMediaMainOverview::~VMediaMainOverview() {
    delete m_loading;
    m_loading = 0;
    delete m_title;
    m_title = 0;
    delete m_periodic_timer;
    m_periodic_timer = 0;
}

// Name is ours: always the stock screen id.
int VMediaMainOverview::GetScreenId() const {
    return kScreen;
}

// 0x00072ae4 VMediaMainOverview::Start
void VMediaMainOverview::Start() {
    const MediaProxyState& state = VMediaProxy::Instance()->GetState();
    m_ipod_seek_lock = state.ipod_seek_lock;
    m_ipod_browse_lock = state.ipod_browse_lock;
    VMediaProxy::Instance()->ResetBallacheIndex();
    // Inlined 0x00072a78: reset, Init, Refresh and start the timers.
    m_loading_countdown = kLoadingTicks;
    m_popup_paused = 0;
    Init();
    Refresh();
    StartQTimer(m_periodic_timer, kTimerMs);
    StartQTimer(m_refresh_timer, kTimerMs);
    m_started = 0;
    m_started = 1;
    VBasePage::Start();
}

// 0x0006df34 VMediaMainOverview::Stop
void VMediaMainOverview::Stop() {
    hmi_wrapper_igdt_set_branch(kBranchInfo, 10);
    hmi_wrapper_igdt_set_branch(kBranchTimes, 0);
    hmi_wrapper_igdt_set_branch(kBranchProgress, 0);
    int index = 5;
    switch (ActualChannel()) {
    case kChAux: index = 4; break;
    case kChUsb: index = 1; break;
    case kChIpod: index = 2; break;
    case kChSd: index = 0; break;
    case kChBt: index = 3; break;
    default: hmi_wrapper_igdt_set_branch(kBranchInfo, 1); break;
    }
    if (m_source) {
        m_source->SetState(0);
        m_source->SetSelectIndex(index);
    }
    if (m_loading) m_loading->SetActive(false);
    StopQTimer(m_periodic_timer);
    StopQTimer(m_refresh_timer);
    m_ff_held = 0;
    m_rw_held = 0;
    VBasePage::Stop();
    VMediaProxy::Instance()->SetRemovedAfterPlaytime(0);
    VMediaProxy::Instance()->SetPlaytimeSeen(0);
    m_popup_paused = 0;
}

// 0x0006bc8c VMediaMainOverview::Pause
void VMediaMainOverview::Pause() {
    VBasePage::Pause();
    m_paused_under_popup = VPageManager::Instance()->IsPopupAboveTop() ? 1 : 0;
    if (!m_paused_under_popup) {
        HideMediaMainPushUp();
        return;
    }
    if (VDisplayProxy::Instance()->GetPopPageState(0x88) == 1) m_popup_paused = 1;
}

// 0x00072b50 VMediaMainOverview::Resume
void VMediaMainOverview::Resume() {
    VBasePage::Resume();
    if (m_paused_under_popup) return;
    Refresh();
    m_popup_paused = 0;
}

// 0x000665e8 VMediaMainOverview::Init
void VMediaMainOverview::Init() {
    VAudioProxy* audio = VAudioProxy::Instance();
    VMediaProxy* media = VMediaProxy::Instance();
    hmi_wrapper_igdt_set_branch(kBranchInfo, 10);
    m_avail_usb = audio->IsMediaDeviceAvailable(kDevUsb);
    m_avail_ipod = audio->IsMediaDeviceAvailable(kDevIpod);
    m_avail_sd = audio->IsMediaDeviceAvailable(kDevSd);
    m_avail_aux = audio->IsMediaDeviceAvailable(kDevAux);
    m_source->SetVisibility(true);
    m_brwlist->SetVisibility(true);
    m_pre->SetVisibility(true);
    m_plpa->SetVisibility(true);
    m_next->SetVisibility(true);
    m_setup->SetVisibility(true);
    m_pushup->SetPushUpVisible(false);
    g_pushupShown = 0;
    m_setup->SetState(0);

    // Browse is enabled while a present device (SD, USB, iPod, AUX order)
    // has a browsable mount status.
    struct Present {
        uint8_t avail;
        int index;
    };
    const Present present[4] = {{m_avail_sd, kDevSd}, {m_avail_usb, kDevUsb}, {m_avail_ipod, kDevIpod},
                                {m_avail_aux, kDevAux}};
    bool browse = false;
    for (int i = 0; i < 4 && !browse; ++i) {
        if (!present[i].avail) continue;
        const uint32_t status = media->GetMediaMountStatus(static_cast<uint8_t>(present[i].index));
        browse = status == 8 || status == 6 || status == 7 || status == 9;
    }
    if (browse || IsRegion2() || IsIpodStatus0()) {
        m_brwlist->SetState(0);
        m_disabled &= ~kDisBrowse;
    } else {
        m_brwlist->SetState(2);
        m_disabled |= kDisBrowse;
    }
    m_pre->SetState(2);
    m_disabled |= kDisPrev;
    m_next->SetState(2);
    m_disabled |= kDisNext;
    hmi_wrapper_igdt_set_branch(kBranchTimes, 0);
    if (ActualChannel() == kChIpod && media->GetState().same_file_check != 0) {
        m_mix->SetVisibility(false);
        m_repeat->SetVisibility(false);
    } else {
        m_mix->SetVisibility(true);
        m_repeat->SetVisibility(true);
        if (IsIpodStatus0()) {
            m_repeat->SetState(2);
            m_repeat->SetSelectIndex(0);
            m_mix->SetState(2);
            m_mix->SetSelectIndex(0);
        } else {
            m_mix->SetState(0);
            m_mix->SetSelectIndex(0);
            m_repeat->SetState(0);
            m_repeat->SetSelectIndex(0);
        }
    }
    SetPlayPauseButton(0, kStrPlay);
    m_plpa->SetState(2);
    m_disabled |= kDisPlay;
    hmi_wrapper_igdt_set_branch(kBranchProgress, 0);
}

// The play/pause button's select index and text (stock inlines the pair).
void VMediaMainOverview::SetPlayPauseButton(int index, uint32_t str_id) {
    if (!m_plpa) {
        LogNull("m_ctrl_plpa", "SetPlayPauseButton", 0);
        return;
    }
    m_plpa->SetSelectIndex(index);
    m_plpa->SetText(0, str_id);
}

// DEVIATION: stock copies VMediaProxy's whole +0x10a0 block (0x000d746c);
// ours rebuilds the page block from the proxy's decoded replies.
void VMediaMainOverview::CopyProxyTrackData() {
    const MediaProxyState& s = VMediaProxy::Instance()->GetState();
    m_data.playing = s.playing;
    m_data.position_valid = s.position_valid;
    m_data.track_number = s.track_number;
    if (s.has_tags) {
        m_data.title_len = s.tags.title_len;
        m_data.album_len = s.tags.album_len;
        m_data.artist_len = s.tags.artist_len;
        CopyText(m_data.title, s.tags.title, s.tags.title_len);
        CopyText(m_data.album, s.tags.album, s.tags.album_len);
        CopyText(m_data.artist, s.tags.artist, s.tags.artist_len);
    }
    if (s.has_names) {
        CopyText(m_data.folder, s.names.folder, s.names.folder_len);
        CopyText(m_data.file, s.names.file, s.names.file_len);
    }
    if (s.has_play_time) {
        m_data.playtime_received = 1;
        const int total = static_cast<int>(s.play_time.total_seconds);
        const int elapsed = static_cast<int>(s.play_time.elapsed_seconds);
        m_data.total_h = total / 3600;
        m_data.total_m = (total % 3600) / 60;
        m_data.total_s = total % 60;
        m_data.elapsed_h = elapsed / 3600;
        m_data.elapsed_m = (elapsed % 3600) / 60;
        m_data.elapsed_s = elapsed % 60;
        FormatMediaElapsedText(m_data.elapsed_h, m_data.elapsed_m, m_data.elapsed_s, m_data.elapsed_text,
                               sizeof(m_data.elapsed_text));
    }
}

// 0x00071fec VMediaMainOverview::Refresh
void VMediaMainOverview::Refresh() {
    const int channel = ActualChannel();
    m_channel = channel;
    if (g_prevChannel == kChAux && channel != kChAux) {
        m_loading_countdown = kLoadingTicks;
        hmi_wrapper_igdt_set_branch(kBranchInfo, 0xe);
    }
    g_prevChannel = m_channel;
    VMediaProxy* media = VMediaProxy::Instance();
    switch (channel) {
    case kChAux:
        m_source->SetSelectIndex(4);
        hmi_wrapper_igdt_set_state(kStateSourceIcon, 8);
        hmi_wrapper_igdt_set_branch(kBranchInfo, 6);
        m_brwlist->SetState(0);
        m_plpa->SetState(2);
        m_plpa->SetSelectIndex(1);
        m_pre->SetState(2);
        m_plpa->SetText(0, kStrPause);
        m_disabled = (m_disabled & ~kDisBrowse) | kDisPrev;
        m_next->SetState(2);
        m_disabled |= kDisNext;
        m_plpa->SetState(2);
        SetPlayPauseButton(0, kStrPlay);
        m_disabled |= kDisPlay;
        hmi_wrapper_igdt_set_branch(kBranchTimes, 0);
        hmi_wrapper_igdt_set_branch(kBranchProgress, 0);
        hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
        break;
    case kChUsb:
        CopyProxyTrackData();
        m_source->SetSelectIndex(1);
        if (media->GetState().play_started == 0) {
            if (!m_data.playing) hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
        } else {
            if (m_seeking && VAudioProxy::Instance()->GetMuteStatus() == 0 && !m_popup_paused) m_seeking = 0;
            SetPlayTime();
            UpdatePlayMode();
            StartPlayback();
        }
        hmi_wrapper_igdt_set_state(kStateSourceIcon, 7);
        break;
    case kChIpod:
        hmi_wrapper_igdt_set_state(kStateSourceIcon, 4);
        CopyProxyTrackData();
        m_source->SetSelectIndex(2);
        if (m_data.total_h * 3600 + m_data.total_m * 60 + m_data.total_s == 0 && !IsIpodStatus0()) {
            hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
            return;
        }
        if (m_seeking && VAudioProxy::Instance()->GetMuteStatus() == 0 && !m_popup_paused) m_seeking = 0;
        SetPlayTime();
        UpdatePlayMode();
        StartPlayback();
        break;
    case kChSd:
        CopyProxyTrackData();
        hmi_wrapper_igdt_set_state(kStateSourceIcon, 6);
        m_source->SetSelectIndex(0);
        if (media->GetState().play_started == 0) {
            if (!m_data.playing) hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
            return;
        }
        if (m_seeking && VAudioProxy::Instance()->GetMuteStatus() == 0 && !m_popup_paused) m_seeking = 0;
        SetPlayTime();
        UpdatePlayMode();
        StartPlayback();
        break;
    case kChBt:
        m_source->SetSelectIndex(3);
        hmi_wrapper_igdt_set_state(kStateSourceIcon, 0);
        if (VBTProxy::Instance()->GetA2dpConnectState() == 0) {
            m_bt_ready = 0;
            hmi_wrapper_igdt_set_branch(kBranchInfo, 0xb);
            hmi_wrapper_igdt_set_branch(kBranchTimes, 0);
            hmi_wrapper_igdt_set_branch(kBranchProgress, 0);
            hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
            if (IsRegion2()) hmi_wrapper_igdt_set_state(kStateSourceIcon, 9);
            hmi_wrapper_igdt_set_text_id(kTextBt1, kStrBtNotConnected1);
            hmi_wrapper_igdt_set_text_id(kTextBt2, kStrBtNotConnected2);
            m_brwlist->SetState(0);
        } else {
            m_bt_ready = 1;
            TrackText();
            UpdatePlayMode();
            StartPlayback();
        }
        break;
    default:
        m_source->SetState(0);
        hmi_wrapper_igdt_set_branch(kBranchInfo, 5);
        if (IsRegion2()) {
            // The no-source text names the last source's error, if any.
            const uint8_t last = VAudioProxy::Instance()->GetLastMediaChannel();
            const bool device_error = (last == kChUsb && media->GetErrorType(1) != 0) ||
                                      (last == kChSd && media->GetErrorType(2) != 0) ||
                                      (last == kChIpod && media->GetErrorType(3) != 0);
            if (device_error) {
                hmi_wrapper_igdt_set_text_id(kTextNoSource1, kStrRegion2NoDevice);
                hmi_wrapper_igdt_set_text_utf8(kTextNoSource2, "");
            } else {
                const int language = VDisplayProxy::Instance()->GetLanguage();
                hmi_wrapper_igdt_set_text_id(kTextNoSource1, kStrNoSource);
                if (language == 1 || language == 0) {
                    hmi_wrapper_igdt_set_text_utf8(kTextNoSource2, "");
                } else {
                    hmi_wrapper_igdt_set_text_id(kTextNoSource2, kStrNoSourceHint);
                }
            }
            switch (last) {
            case kChUsb:
                hmi_wrapper_igdt_set_state(kStateSourceIcon, 0xc);
                m_source->SetSelectIndex(1);
                break;
            case kChIpod:
                hmi_wrapper_igdt_set_state(kStateSourceIcon, 10);
                m_source->SetSelectIndex(2);
                break;
            case kChSd:
                hmi_wrapper_igdt_set_state(kStateSourceIcon, 0xb);
                m_source->SetSelectIndex(0);
                break;
            case kChAux:
                hmi_wrapper_igdt_set_state(kStateSourceIcon, 0xd);
                m_source->SetSelectIndex(4);
                break;
            case kChBt:
                hmi_wrapper_igdt_set_state(kStateSourceIcon, 9);
                m_source->SetSelectIndex(3);
                break;
            default:
                hmi_wrapper_igdt_set_state(kStateSourceIcon, 2);
                m_source->SetSelectIndex(5);
                break;
            }
        } else {
            hmi_wrapper_igdt_set_state(kStateSourceIcon, 2);
            m_source->SetSelectIndex(5);
            const int language = VDisplayProxy::Instance()->GetLanguage();
            hmi_wrapper_igdt_set_text_id(kTextNoSource1, kStrNoSource);
            if (language == 1 || language == 0) {
                hmi_wrapper_igdt_set_text_utf8(kTextNoSource2, "");
            } else {
                hmi_wrapper_igdt_set_text_id(kTextNoSource2, kStrNoSourceHint);
            }
        }
        hmi_wrapper_igdt_set_branch(kBranchTimes, 0);
        hmi_wrapper_igdt_set_branch(kBranchProgress, 0);
        hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
        m_pre->SetState(2);
        m_disabled |= kDisPrev;
        m_next->SetState(2);
        m_disabled |= kDisNext;
        m_plpa->SetState(2);
        SetPlayPauseButton(0, kStrPlay);
        m_disabled |= kDisPlay;
        break;
    }
}

// 0x00070588 VMediaMainOverview::setPlayTime
void VMediaMainOverview::SetPlayTime() {
    const int total = m_data.total_h * 3600 + m_data.total_m * 60 + m_data.total_s;
    int elapsed = m_data.elapsed_h * 3600 + m_data.elapsed_m * 60 + m_data.elapsed_s;
    if (total == 0) snprintf(m_data.elapsed_text, sizeof(m_data.elapsed_text), "--:-- ");
    int rem_h = 0;
    int rem_m = 0;
    FormatMediaRemainingText(total, elapsed, m_data.remaining_text, sizeof(m_data.remaining_text), &rem_h, &rem_m);
    const int width = MediaProgressFill(elapsed, total);
    const bool ipod_radio = ActualChannel() == kChIpod && VMediaProxy::Instance()->GetState().same_file_check;
    const bool live = ipod_radio && !m_data.position_valid;
    if (ipod_radio) {
        if (live) {
            strcpy(m_data.elapsed_text, "--:-- ");
            strcpy(m_data.remaining_text, IpodLiveText());
            elapsed = rem_h = rem_m = 0;
            SetState(m_next, 2, "m_ctrl_next", 0xb9c);
        } else {
            SetState(m_next, 0, "m_ctrl_next", 0xba4);
        }
    }
    if (!m_seeking) {
        hmi_wrapper_igdt_set_text_tabular_ascii(kTextElapsed, m_data.elapsed_text);
        if (live) hmi_wrapper_igdt_set_text_utf8(kTextRemaining, m_data.remaining_text);
        else hmi_wrapper_igdt_set_text_tabular_ascii(kTextRemaining, m_data.remaining_text);
        if (elapsed == 0) {
            m_indicator_w = 0;
            m_slider->MoveTo(kMediaProgressX, kMediaProgressY);
            hmi_wrapper_igdt_set_group_width(kGroupProgressFg, static_cast<int16_t>(m_indicator_w));
        }
        if (total == 0) {
            m_indicator_w = 0;
            m_slider->MoveTo(kMediaProgressX, kMediaProgressY);
            hmi_wrapper_igdt_set_group_width(kGroupProgressFg, static_cast<int16_t>(m_indicator_w));
        } else if (width < kMediaProgressW + 1 || !m_data.playing) {
            m_progress_w = width;
            m_slider->MoveTo(width + kMediaProgressX, kMediaProgressY);
            m_indicator_w = width;
            hmi_wrapper_igdt_set_group_width(kGroupProgressFg, static_cast<int16_t>(width));
        }
        SetRemainingTimeX(rem_h, rem_m);
    }
    if (m_ipod_pending && !IsIpodStatus0()) {
        hmi_wrapper_igdt_set_branch(kBranchProgress, 1);
        m_ipod_pending = 0;
    }
    if (ActualChannel() == kChBt) {
        TrackText();
        return;
    }
    if (m_loading_countdown >= 0) {
        if (m_loading) m_loading->SetActive(false);
        UpdatePlayMode();
        TrackText();
        StartPlayback();
        VMediaProxy::Instance()->SetPlayStarted(1);
        m_loading_countdown = -1;
    }
}

// 0x0006e104 VMediaMainOverview::SetRemainingTimeX (name ours)
void VMediaMainOverview::SetRemainingTimeX(int rem_h, int rem_m) {
    if (!m_data.playing) {
        hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
        return;
    }
    hmi_wrapper_igdt_set_branch(kBranchPlaying, 1);
    int16_t x = 0;
    if (MediaRemainingLabelX(rem_h, rem_m, &x)) hmi_wrapper_igdt_set_x(kNodeRemaining, x);
}

// 0x0006f778 VMediaMainOverview::IsCtrlBarBtnGlow
bool VMediaMainOverview::IsCtrlBarBtnGlow() const {
    return m_next->GetState() == 1 || m_pre->GetState() == 1 || m_brwlist->GetState() == 1;
}

// 0x0006fec0 VMediaMainOverview::startPlayback (name ours)
void VMediaMainOverview::StartPlayback() {
    const int channel = ActualChannel();
    if (channel != kChCd && channel != kChUsb && channel != kChIpod && channel != kChSd && channel != kChBt) return;
    m_brwlist->SetState(0);
    const bool ipod0 = IsIpodStatus0();
    if (channel == kChIpod && VMediaProxy::Instance()->GetState().same_file_check != 0) {
        SetState(m_pre, 2, "m_ctrl_pre", 0xac6);
    } else {
        SetState(m_pre, ipod0 ? 2 : 0, "m_ctrl_pre", 0xad0);
    }
    const uint8_t mute = VAudioProxy::Instance()->GetMuteStatus();
    if (!IsCtrlBarBtnGlow()) {
        if (channel == kChBt) {
            m_plpa->SetState(VBTProxy::Instance()->GetState().avrcp ? 0 : 2);
        } else {
            m_plpa->SetState(ipod0 ? 2 : 0);
        }
    }
    if (mute == 1) {
        SetPlayPauseButton(0, kStrPlay);
        if (!IsPowerRestricted()) hmi_wrapper_igdt_set_branch(kBranchMute, 0);
        m_play_state = 0;
    } else {
        SetPlayPauseButton(1, kStrPause);
        hmi_wrapper_igdt_set_branch(kBranchMute, 1);
        m_play_state = 1;
    }
    if (!m_next_pressed) {
        if (channel == kChIpod && VMediaProxy::Instance()->GetState().same_file_check != 0) {
            SetState(m_next, m_data.position_valid ? 0 : 2, "m_ctrl_next", 0xb0c);
        } else {
            SetState(m_next, ipod0 ? 2 : 0, "m_ctrl_next", 0xb1a);
        }
    }
    m_disabled &= ~(kDisBrowse | kDisPrev | kDisPlay | kDisNext);
    if (channel == kChBt) {
        UpdateBtPlayback();
        UpdateBtPlayTime();
    } else {
        hmi_wrapper_igdt_set_branch(kBranchTimes, 1);
        if (ipod0) {
            hmi_wrapper_igdt_set_branch(kBranchProgress, 0);
            m_ipod_pending = 1;
        } else {
            hmi_wrapper_igdt_set_branch(kBranchProgress, 1);
        }
    }
    m_playback_started = 1;
}

void VMediaMainOverview::UpdateBtPlayback() {
    m_data.playing = VBTProxy::Instance()->GetState().IsPlaying();
    m_play_state = m_data.playing && VAudioProxy::Instance()->GetMuteStatus() != 1;
    SetPlayPauseButton(m_play_state ? 1 : 0, m_play_state ? kStrPause : kStrPlay);
}

void VMediaMainOverview::UpdateBtPlayTime() {
    const BtState bt = VBTProxy::Instance()->GetState();
    const bool has_times = bt.elapsed_ms != UINT32_MAX && bt.duration_ms != UINT32_MAX;
    hmi_wrapper_igdt_set_branch(kBranchProgress, has_times);
    hmi_wrapper_igdt_set_branch(kBranchTimes, has_times);
    if (!has_times) return;
    const unsigned total = bt.duration_ms / 1000;
    const unsigned elapsed = bt.elapsed_ms / 1000;
    m_data.total_h = total / 3600;
    m_data.total_m = total % 3600 / 60;
    m_data.total_s = total % 60;
    m_data.elapsed_h = elapsed / 3600;
    m_data.elapsed_m = elapsed % 3600 / 60;
    m_data.elapsed_s = elapsed % 60;
    FormatMediaElapsedText(m_data.elapsed_h, m_data.elapsed_m, m_data.elapsed_s,
                           m_data.elapsed_text, sizeof(m_data.elapsed_text));
    SetPlayTime();
}

// 0x000683fc VMediaMainOverview::updatePlayMode
void VMediaMainOverview::UpdatePlayMode() {
    const int channel = ActualChannel();
    if (channel == kChBt) {
        const BtState bt = VBTProxy::Instance()->GetState();
        m_mix->SetVisibility(bt.shuffle_supported != 0);
        m_repeat->SetVisibility(bt.repeat_supported != 0);
        m_mix->SetState(bt.shuffle_supported ? 0 : 2);
        m_repeat->SetState(bt.repeat_supported ? 0 : 2);
        m_mix->SetSelectIndex(bt.shuffle ? 1 : 0);
        m_repeat->SetSelectIndex(bt.repeat > 2 ? 1 : bt.repeat);
        return;
    }
    if (channel == kChIpod && VMediaProxy::Instance()->GetState().same_file_check != 0) {
        m_mix->SetVisibility(false);
        m_repeat->SetVisibility(false);
        return;
    }
    m_mix->SetVisibility(true);
    m_repeat->SetVisibility(true);
    if (IsIpodStatus0() || (channel == kChIpod && m_ipod_seek_lock != 0)) {
        const int state = IsIpodStatus0() ? 2 : 0;
        m_mix->SetState(state);
        m_mix->SetSelectIndex(0);
        m_repeat->SetState(state);
        m_repeat->SetSelectIndex(0);
        return;
    }
    int mix = 0;
    int repeat = 0;
    if (!MediaPlayModeIndices(VMediaProxy::Instance()->GetAutoMode(), &mix, &repeat)) return;
    m_mix->SetState(0);
    if (mix >= 0) m_mix->SetSelectIndex(mix);
    if (repeat >= 0) {
        m_repeat->SetState(0);
        m_repeat->SetSelectIndex(repeat);
    }
}

// Derived from 0x00067174: display the device name in the metadata row.
void VMediaMainOverview::SetMediaDeviceName() {
    m_flag11cb = 1;
    hmi_wrapper_igdt_set_text_utf8(kTextArtist, "");
    hmi_wrapper_igdt_set_text_utf8(kTextAlbum, VMediaProxy::Instance()->GetState().ipod_name);
}

// 0x00067754 VMediaMainOverview::TrackText
void VMediaMainOverview::TrackText() {
    m_flag11cb = 0;
    const int channel = ActualChannel();
    if (channel == kChAux) return;
    if (channel == kChBt) {
        const BtState bt = VBTProxy::Instance()->GetState();
        if (!bt.Connected(kBtProfileA2dp)) return;
        hmi_wrapper_igdt_set_text_utf8(kTextArtist, bt.artist.c_str());
        hmi_wrapper_igdt_set_text_utf8(kTextAlbum, bt.album.c_str());
        if (m_title) m_title->SetText(bt.title.c_str(), 0);
        hmi_wrapper_igdt_set_branch(kBranchInfo, 0xc);
        return;
    }
    if (IsIpodStatus0()) {
        SetMediaDeviceName();
        return;
    }
    if (m_data.album_len < 2) {
        hmi_wrapper_igdt_set_text_utf8(kTextArtist, "");
        hmi_wrapper_igdt_set_text_utf8(kTextAlbum, m_data.artist_len < 2 ? "" : m_data.artist);
    } else {
        hmi_wrapper_igdt_set_text_utf8(kTextArtist, m_data.artist_len < 2 ? "" : m_data.artist);
        hmi_wrapper_igdt_set_text_utf8(kTextAlbum, m_data.album);
    }
    // 0x00066b08: the title line.
    if (!m_title) {
        LogNull("m_text_title", "SetTitleText", 0x5c2);
    } else {
        m_title->SetText(m_data.title_len == 1 ? m_data.folder : m_data.title, 0);
    }
    hmi_wrapper_igdt_set_branch(kBranchInfo, 0xc);
}

// 0x0006a200 VMediaMainOverview::SetPushUpShown
void VMediaMainOverview::SetPushUpShown(bool shown) {
    g_pushupShown = shown;
}

// 0x0006bbcc VMediaMainOverview::HideMediaMainPushUp
void VMediaMainOverview::HideMediaMainPushUp() {
    if (!m_pushup->IsPushUpVisible()) return;
    m_pushup->SetPushUpVisible(false);
    g_pushupShown = 0;
}

// 0x000699f8 VMediaMainOverview::updatePushup
void VMediaMainOverview::updatePushup() {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (m_pu_sd) m_pu_sd->SetText(0, kStrSdCard);
    if (m_pu_bt) m_pu_bt->SetText(0, kStrBtAudio);
    if (m_pu_aux) m_pu_aux->SetText(0, kStrAux);
    m_avail_usb = audio->IsMediaDeviceAvailable(kDevUsb);
    m_avail_ipod = audio->IsMediaDeviceAvailable(kDevIpod);
    m_avail_sd = audio->IsMediaDeviceAvailable(kDevSd);
    m_avail_aux = audio->IsMediaDeviceAvailable(kDevAux);
    m_pushup_updated = 1;
    if (m_pu_usb_ipod) {
        if (m_avail_usb) {
            m_pu_usb_ipod->SetState(0);
            m_pu_usb_ipod->SetSelectIndex(0);
        } else if (m_avail_ipod) {
            m_pu_usb_ipod->SetState(0);
            m_pu_usb_ipod->SetSelectIndex(1);
        } else {
            m_pu_usb_ipod->SetState(2);
            m_pu_usb_ipod->SetSelectIndex(0);
        }
        m_pu_usb_ipod->SetText(0, kStrUsb);
    }
    SetState(m_pu_aux, m_avail_aux ? 0 : 2, "m_pu_aux", 0x11de);
    SetState(m_pu_sd, m_avail_sd ? 0 : 2, "m_pu_sd", 0x11eb);
    if (IsBtAudioOffered()) {
        m_pushup->SetItemShown(kPushUpRowBt, true);
        SetState(m_pu_bt, 0, "m_pu_bt", 0x11fb);
    } else {
        m_pushup->SetItemShown(kPushUpRowBt, false);
    }
}

// Stock 0x00072b88 (no decompile export; ported from the disassembly).
void VMediaMainOverview::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && ActualChannel() == kChBt) {
        if (msg.sub == 7 || msg.sub == 8 || msg.sub == 0x15 || msg.sub == 0x53) {
            Refresh();
        } else if (msg.sub == 0x0b) {
            TrackText();
        } else if (msg.sub == 0x52) {
            TrackText();
            UpdateBtPlayTime();
        } else if (msg.sub == 0x1a || msg.sub == 0x1b || msg.sub == 0x4c || msg.sub == 0x4d) {
            UpdatePlayMode();
        } else if (msg.sub == 0x1e || msg.sub == 0x28) {
            if (m_bt_ready) UpdateBtPlayTime();
        } else if (msg.sub == 0x0d || msg.sub == 0x74) {
            UpdateBtPlayback();
        }
        return;
    }
    if (msg.type != kDisplayMsgMedia || msg.len == 0 || msg.grp != 0x2a || msg.len <= 2) return;
    VAudioProxy* audio = VAudioProxy::Instance();
    const uint8_t* d = msg.data;
    const uint32_t len = msg.len;
    switch (d[0]) {
    case 0x05:
        if (len > 5 && audio->IsCurrentMediaSource(d[3])) m_data.track_number = (d[1] << 8) | d[2];
        break;
    case 0x0b: {
        if (len <= 11 || !audio->IsCurrentMediaSource(d[8])) break;
        VMediaProxy* media = VMediaProxy::Instance();
        const uint8_t pending = media->GetPendingBallacheIndex();
        if (pending != 0 && d[9] != 0) {
            if (pending != d[9]) break;
            media->ResetBallacheIndex();
        }
        m_data.playtime_received = 1;
        int minutes = (d[1] << 8) | d[2];
        int hours = 0;
        if (minutes > 59) {
            hours = minutes / 60;
            minutes %= 60;
        }
        m_data.elapsed_h = hours;
        m_data.elapsed_m = minutes;
        m_data.elapsed_s = d[3];
        FormatMediaElapsedText(hours, minutes, d[3], m_data.elapsed_text, sizeof(m_data.elapsed_text));
        m_data.playing = d[7] == 1;
        minutes = (d[4] << 8) | d[5];
        hours = 0;
        if (minutes > 59) {
            hours = minutes / 60;
            minutes %= 60;
        }
        m_prev_progress = m_progress_w;
        m_prev_progress_valid = 1;
        m_data.total_h = hours;
        m_data.total_m = minutes;
        m_data.total_s = d[6];
        m_data.position_valid = (hours | minutes | d[6]) != 0;
        SetPlayTime();
        if (m_data.elapsed_h == 0 && m_data.elapsed_m == 0 && m_data.elapsed_s == 0 && m_seeking) {
            m_indicator_btn->SetState(0);
            m_seek_blocked = 1;
            m_seeking = 0;
            m_slider->SetLocked(true);
        }
        if ((m_data.total_h | m_data.total_m | m_data.total_s) != 0 && m_track_text_pending) {
            TrackText();
            m_track_text_pending = 0;
        }
        break;
    }
    case 0x0d:
        if (len > 4 && ActualChannel() == kChIpod) {
            const MediaProxyState& state = VMediaProxy::Instance()->GetState();
            if (state.play_mode == '0') {
                SetMediaDeviceName();
                hmi_wrapper_igdt_set_branch(kBranchProgress, 0);
                m_ipod_pending = 1;
                m_repeat->SetState(2);
                m_repeat->SetSelectIndex(0);
                m_mix->SetState(2);
                m_mix->SetSelectIndex(0);
                m_pre->SetState(2);
                m_next->SetState(2);
                m_plpa->SetState(2);
            } else if (state.play_mode != 0x60 && state.play_mode != 0x70) {
                UpdatePlayMode();
                m_pre->SetState(state.same_file_check ? 2 : 0);
                m_next->SetState(state.same_file_check && !m_data.position_valid ? 2 : 0);
                if (!IsCtrlBarBtnGlow()) m_plpa->SetState(0);
                if (m_ipod_pending) {
                    hmi_wrapper_igdt_set_branch(kBranchProgress, 1);
                    m_ipod_pending = 0;
                }
            }
        }
        break;
    case 0x0e:
        if (len > 4 && audio->IsCurrentMediaSource(d[2])) UpdatePlayMode();
        break;
    case 0x0f: {
        if (len <= 11 || !audio->IsCurrentMediaSource(d[1])) break;
        const int title_len = (d[2] << 8) | d[3];
        const int album_len = (d[4] << 8) | d[5];
        const int artist_len = (d[6] << 8) | d[7];
        const int genre_len = (d[8] << 8) | d[9];
        m_data.title_len = title_len;
        m_data.album_len = album_len;
        m_data.artist_len = artist_len;
        if (static_cast<int>(len) <= 15 + title_len + album_len + artist_len + genre_len) break;
        if (title_len > 256 || album_len > 256 || artist_len > 256) break;
        const uint8_t* p = d + 0xe;
        CopyText(m_data.title, p, title_len);
        CopyText(m_data.album, p + title_len, album_len);
        CopyText(m_data.artist, p + title_len + album_len, artist_len);
        if (m_loading_countdown != -1) break;
        // DEVIATION: stock compares the tags with its static caches and
        // redraws only on a change; redrawing equal texts is invisible.
        if (memcmp(&m_data.elapsed_h, &m_data.total_h, 3 * sizeof(int32_t)) == 0) m_track_text_pending = 1;
        TrackText();
        break;
    }
    case 0x10: {
        if (len <= 7 || !audio->IsCurrentMediaSource(d[1])) break;
        const int folder_len = (d[2] << 8) | d[3];
        const int file_len = (d[4] << 8) | d[5];
        if (static_cast<int>(len) <= 9 + folder_len + file_len) break;
        if (folder_len > 256 || file_len > 256) break;
        CopyText(m_data.folder, d + 8, folder_len);
        CopyText(m_data.file, d + 8 + folder_len, file_len);
        break;
    }
    case 0x17: {
        updatePushup();
        Refresh();
        if (IsRegion2()) break;
        bool any = false;
        const int order[5] = {kDevUsb, kDevSd, kDevIpod, kDevAux, kDevBt};
        for (int i = 0; i < 5 && !any; ++i) any = audio->IsMediaDeviceAvailable(order[i]);
        if (!any) {
            m_brwlist->SetState(2);
            m_disabled |= kDisBrowse;
        }
        break;
    }
    case 0x1a:
    case 0x1b:
    case 0x29: {
        bool enable = audio->IsMediaDeviceAvailable(kDevUsb);
        const int order[4] = {kDevIpod, kDevSd, kDevAux, kDevBt};
        for (int i = 0; i < 4 && !enable; ++i) enable = audio->IsMediaDeviceAvailable(order[i]);
        if (enable || IsRegion2()) {
            m_brwlist->SetState(0);
            m_disabled &= ~kDisBrowse;
        } else {
            m_brwlist->SetState(2);
            m_disabled |= kDisBrowse;
        }
        break;
    }
    case 0x31:
        if (len > 4) {
            m_ipod_browse_lock = d[1];
            m_ipod_seek_lock = d[2];
            UpdatePlayMode();
        }
        break;
    case 0x36:
        if (ActualChannel() == kChIpod) UpdatePlayMode();
        break;
    default:
        break;
    }
}

// 0x0006bf74 VMediaMainOverview::OnSourceClicked
void VMediaMainOverview::OnSourceClicked(Item*, int32_t, int32_t) {
    if (!m_pushup->IsPushUpVisible()) {
        updatePushup();
        m_pushup->SetPushUpVisible(true);
        g_pushupShown = 1;
    } else {
        m_pushup->SetPushUpVisible(false);
        g_pushupShown = 0;
    }
}

// 0x0006c0bc VMediaMainOverview::OnBrwlistClicked
void VMediaMainOverview::OnBrwlistClicked(Item*, int32_t, int32_t) {
    if (m_ipod_browse_lock != 0) return;
    HideMediaMainPushUp();
    VMediaProxy::Instance()->OnNotifyLanguage();
    VDisplayProxy::Instance()->PushPage(kScrMediaBrowse);
}

// 0x0006c298 VMediaMainOverview::OnPreClicked
void VMediaMainOverview::OnPreClicked(Item*, int32_t, int32_t) {
    if (m_skip_click) {
        m_skip_click = 0;
        return;
    }
    const int channel = ActualChannel();
    HideMediaMainPushUp();
    if (!m_holding) {
        if (MediaTransportBlockedByCall()) return;
        if (channel == kChBt) {
            SendBtTransport(0x14);
            DisplayUpdateForShortPressPreviousOrNext(0);
            m_bt_skip = 1;
            return;
        }
        VMediaProxy::Instance()->OnPreviousOpera();
        DisplayUpdateForShortPressPreviousOrNext(0);
        return;
    }
    m_holding = 0;
    if (channel == kChBt) {
        VBTProxy::Instance()->SendCommand(BtMakeCommand(0x19));
        return;
    } else if (channel == kChIpod) {
        VMediaProxy::Instance()->OnPlayOpera(1);  // 0x000d5e98 with release 1
        VMediaProxy::Instance()->SetHmiPlayMode(1);
        VAudioProxy::Instance()->onSetUnMuteCmd();
        return;
    }
    VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
}

// 0x0006c508 VMediaMainOverview::OnPreHold
void VMediaMainOverview::OnPreHold(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) return;
    m_rw_held = 1;
    if (IsPowerRestricted()) {
        VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
        return;
    }
    HideMediaMainPushUp();
    m_holding = 1;
    if (ActualChannel() == kChBt) {
        SendBtTransport(0x17);
    } else {
        VMediaProxy::Instance()->OnRwOpera();
        VAudioProxy* audio = VAudioProxy::Instance();
        if (audio->GetAudioMode() == kChIpod && audio->GetMuteStatus() == 1) audio->onSetUnMuteCmd();
    }
    m_holding = 1;
}

// 0x0006ce78 VMediaMainOverview::OnPreLeave
void VMediaMainOverview::OnPreLeave(Item*, int32_t, int32_t) {
    if (!m_holding) return;
    m_holding = 0;
    m_rw_held = 0;
    if (ActualChannel() == kChBt) {
        VBTProxy::Instance()->SendCommand(BtMakeCommand(0x19));
        return;
    }
    if (!IsPowerRestricted()) VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
}

// 0x0006c65c VMediaMainOverview::OnPauseClicked
void VMediaMainOverview::OnPauseClicked(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) return;
    VDisplayProxy::Instance()->SetMediaPlayContext(1);
    if (m_ipod_next && ActualChannel() == kChIpod) DisplayUpdateForShortPressPreviousOrNext(1);
    if (!m_play_state) {
        if (IsPowerRestricted()) {
            VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
            return;
        }
        HideMediaMainPushUp();
        VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
        m_play_state = 1;
        return;
    }
    HideMediaMainPushUp();
    const uint8_t status = VMediaProxy::Instance()->GetPlayMode();
    if (ActualChannel() == kChIpod && (status == '`' || status == 'p')) {
        VMediaProxy::Instance()->OnLongReleasePauseToIpod(2);
        VMediaProxy::Instance()->SetHmiPlayMode(0);
        VAudioProxy::Instance()->onSetMuteCmd();
    } else {
        VMediaProxy::Instance()->ControlHMIPlayMode(0, 1, false);
    }
    m_play_state = 0;
}

// 0x0006cb7c VMediaMainOverview::OnNextClicked
void VMediaMainOverview::OnNextClicked(Item*, int32_t, int32_t) {
    if (m_skip_click) {
        m_skip_click = 0;
        return;
    }
    const int channel = ActualChannel();
    HideMediaMainPushUp();
    if (!m_holding) {
        if (MediaTransportBlockedByCall()) return;
        m_next_pressed = 0;
        if (channel == kChBt) {
            SendBtTransport(0x15);
            DisplayUpdateForShortPressPreviousOrNext(1);
            m_bt_skip = 1;
        } else {
            VMediaProxy::Instance()->OnNextOpera();
            DisplayUpdateForShortPressPreviousOrNext(1);
        }
    } else {
        m_holding = 0;
        if (channel == kChIpod) {
            VMediaProxy::Instance()->OnPlayOpera(1);  // 0x000d5e98 with release 1
            VMediaProxy::Instance()->SetHmiPlayMode(1);
            VAudioProxy::Instance()->onSetUnMuteCmd();
        } else {
            if (channel == kChBt) VBTProxy::Instance()->SendCommand(BtMakeCommand(0x18));
            else VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
        }
    }
    m_ipod_next = 0;
}

// 0x0006cd30 VMediaMainOverview::OnNextHold
void VMediaMainOverview::OnNextHold(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) return;
    m_ff_held = 1;
    if (IsPowerRestricted()) {
        VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
        return;
    }
    HideMediaMainPushUp();
    if (ActualChannel() == kChBt) {
        SendBtTransport(0x16);
    } else {
        VMediaProxy::Instance()->OnFfOpera();
        VAudioProxy* audio = VAudioProxy::Instance();
        if (audio->GetAudioMode() == kChIpod && audio->GetMuteStatus() == 1) audio->onSetUnMuteCmd();
    }
    m_holding = 1;
}

// 0x0006cf34 VMediaMainOverview::OnNextLeave
void VMediaMainOverview::OnNextLeave(Item*, int32_t, int32_t) {
    if (!m_holding) return;
    m_holding = 0;
    m_ff_held = 0;
    if (ActualChannel() == kChBt) {
        VBTProxy::Instance()->SendCommand(BtMakeCommand(0x18));
        return;
    }
    if (!IsPowerRestricted()) VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
}

// 0x0006c9c0 VMediaMainOverview::OnPlaypreClicked
void VMediaMainOverview::OnPlaypreClicked(Item*, int32_t, int32_t) {
    if (IsPowerRestricted() || m_play_state) return;
    HideMediaMainPushUp();
    QTimer::singleShot(50, this, SLOT(OnDelaysendPlayToMediaIPod()));
    m_play_state = 1;
}

// 0x0006c8a8 VMediaMainOverview::OnPlaynextClicked
void VMediaMainOverview::OnPlaynextClicked(Item*, int32_t, int32_t) {
    if (IsPowerRestricted() || m_play_state) return;
    HideMediaMainPushUp();
    QTimer::singleShot(50, this, SLOT(OnDelaysendPlayToMediaIPod()));
    m_play_state = 1;
}

// 0x0006c9a0 VMediaMainOverview::OnDelaysendPlayToMediaIPod
void VMediaMainOverview::OnDelaysendPlayToMediaIPod() {
    VMediaProxy::Instance()->SetHmiPlayMode(1);
    VMediaProxy::Instance()->OnPlayOpera(0);
}

// 0x0006cff0 VMediaMainOverview::OnSetupClicked
void VMediaMainOverview::OnSetupClicked(Item*, int32_t, int32_t) {
    HideMediaMainPushUp();
    VDisplayProxy::Instance()->PushPage(kScrMediaSetup);
}

// 0x0006d0bc VMediaMainOverview::OnRepeatClicked
void VMediaMainOverview::OnRepeatClicked(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) return;
    const int channel = ActualChannel();
    if (channel == kChIpod && m_ipod_seek_lock != 0) {
        VPageManager::Instance()->SetPopupMessage(0xe);
        VDisplayProxy::Instance()->ShowPopPage(0x16);
        return;
    }
    if (channel == kChBt) {
        VBTProxy* bt = VBTProxy::Instance();
        const BtState state = bt->GetState();
        bt->SendCommand(BtCyclePlayerMode(2, state.repeat, state.repeat_supported));
        if (VAudioProxy::Instance()->GetMuteStatus() == 1) VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
        return;
    }
    if (IsPowerRestricted()) {
        VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
        return;
    }
    VMediaProxy::Instance()->OnRepeatOpera();
    if (VMediaProxy::Instance()->GetPlayMode() == 0) VMediaProxy::Instance()->pauseRelease();
}

// 0x0006d18c VMediaMainOverview::OnMixClicked
void VMediaMainOverview::OnMixClicked(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) return;
    const int channel = ActualChannel();
    if (channel == kChIpod && m_ipod_seek_lock != 0) {
        VPageManager::Instance()->SetPopupMessage(0xe);
        VDisplayProxy::Instance()->ShowPopPage(0x16);
        return;
    }
    if (channel == kChBt) {
        VBTProxy* bt = VBTProxy::Instance();
        const BtState state = bt->GetState();
        bt->SendCommand(BtCyclePlayerMode(3, state.shuffle, state.shuffle_supported));
        if (VAudioProxy::Instance()->GetMuteStatus() == 1) VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
        return;
    }
    if (IsPowerRestricted()) {
        VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
        return;
    }
    VMediaProxy::Instance()->OnShuffleOpera();
    if (VMediaProxy::Instance()->GetPlayMode() == 0) VMediaProxy::Instance()->pauseRelease();
}

// 0x0006d728 VMediaMainOverview::OnPuSdClicked
void VMediaMainOverview::OnPuSdClicked(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) {
        HideMediaMainPushUp();
        return;
    }
    const int channel = ActualChannel();
    if (!m_avail_sd) return;
    SetState(m_pu_sd, 0, "m_pu_sd", 0x1290);
    m_pushup->SetPushUpVisible(false);
    g_pushupShown = 0;
    if (channel == kChSd) return;
    VAudioProxy* audio = VAudioProxy::Instance();
    VMediaProxy* media = VMediaProxy::Instance();
    if (IsRegion2()) {
        audio->SetActualAudioChannel(kChSd);
        audio->SetAudioMediaChannelForMediaPage(kDevSd);
        return;
    }
    const uint8_t error = media->GetErrorType(2);
    if (error == 0) {
        audio->SetAudioMediaChannelForMediaPage(kDevSd);
    } else if (error == 3) {
        VDisplayProxy::Instance()->ShowPopPage(0x6e);
        media->SetErrorCode(6);
    } else if (error == 2) {
        VDisplayProxy::Instance()->ShowPopPage(0x62);
        media->SetErrorCode(0xb);
    } else if (error == 1) {
        VDisplayProxy::Instance()->ShowPopPage(0x62);
        media->SetErrorCode(5);
    }
}

// 0x0006d258 VMediaMainOverview::OnPuUsbIpodClicked
void VMediaMainOverview::OnPuUsbIpodClicked(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) {
        HideMediaMainPushUp();
        return;
    }
    const int channel = ActualChannel();
    VAudioProxy* audio = VAudioProxy::Instance();
    VMediaProxy* media = VMediaProxy::Instance();
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (m_avail_usb) {
        if (m_pu_usb_ipod) {
            m_pu_usb_ipod->SetState(0);
            m_pu_usb_ipod->SetSelectIndex(0);
        }
        m_pushup->SetPushUpVisible(false);
        g_pushupShown = 0;
        if (channel == kChUsb) return;
        if (IsRegion2()) {
            audio->SetActualAudioChannel(kChUsb);
            audio->SetAudioMediaChannelForMediaPage(kDevUsb);
            return;
        }
        const uint8_t error = media->GetErrorType(1);
        if (error == 0) {
            audio->SetAudioMediaChannelForMediaPage(kDevUsb);
        } else if (error == 3) {
            display->ShowPopPage(0x6e);
            media->SetErrorCode(4);
        } else if (error == 2) {
            display->ShowPopPage(99);
            media->SetErrorCode(10);
        } else if (error == 1) {
            display->ShowPopPage(99);
            media->SetErrorCode(3);
        }
        return;
    }
    if (!m_avail_ipod) return;
    if (m_pu_usb_ipod) {
        m_pu_usb_ipod->SetState(0);
        m_pu_usb_ipod->SetSelectIndex(1);
    }
    m_pushup->SetPushUpVisible(false);
    g_pushupShown = 0;
    if (channel == kChIpod) return;
    if (IsRegion2()) {
        audio->SetActualAudioChannel(kChIpod);
        audio->SetAudioMediaChannelForMediaPage(kDevIpod);
        return;
    }
    const uint8_t error = media->GetErrorType(3);
    if (error == 0) {
        audio->SetAudioMediaChannelForMediaPage(kDevIpod);
    } else if (error == 3) {
        display->ShowPopPage(0x17);
        media->SetErrorCode(8);
    } else if (error == 2) {
        display->ShowPopPage(0x95);
        media->SetErrorCode(0xc);
    } else if (error == 1) {
        display->ShowPopPage(0x18);
        media->SetErrorCode(7);
    }
}

// TODO(phase3i): App-Connect / CarPlay / Android Auto exclusion (popup 0xa1).
// 0x0006d948 VMediaMainOverview::OnPuBtClicked
void VMediaMainOverview::OnPuBtClicked(Item*, int32_t, int32_t) {
    if (!m_pushup_updated || !IsBtAudioOffered()) return;
    SetState(m_pu_bt, 0, "m_pu_bt", 0x1327);
    m_pushup->SetPushUpVisible(false);
    g_pushupShown = 0;
    VDisplayProxy* display = VDisplayProxy::Instance();
    const BtState bt = VBTProxy::Instance()->GetState();
    if (!bt.powered) {
        display->PushPage(0x5d);
    } else if (ActualChannel() != kChBt && bt.call_count != 0) {
        display->ShowPopPage(0x1c);
    } else if (ActualChannel() != kChBt && bt.Connected(kBtProfileA2dp)) {
        VAudioProxy::Instance()->SetAudioMediaChannelForMediaPage(kDevBt);
    } else {
        display->PushPage(kScrMediaBtSelection);
    }
}

// STOCK-QUIRK: the AUX row hides the push-up without clearing the wanted
// flag (0x00973fd0).
// 0x0006dbf0 VMediaMainOverview::OnPuAuxClicked
void VMediaMainOverview::OnPuAuxClicked(Item*, int32_t, int32_t) {
    if (MediaTransportBlockedByCall()) {
        HideMediaMainPushUp();
        return;
    }
    const int channel = ActualChannel();
    if (!m_avail_aux) return;
    m_pushup->SetPushUpVisible(false);
    if (channel != kChAux) VAudioProxy::Instance()->SetAudioMediaChannelForMediaPage(kDevAux);
}

// The indicator move shared by the progress / slider slots (stock inlines
// it; name ours).
void VMediaMainOverview::MoveIndicator(int x) {
    if (x <= kMediaProgressX) {
        m_slider->MoveTo(kMediaProgressX, kMediaProgressY);
        x = 0;
    } else if (static_cast<unsigned>(x - (kMediaProgressX + 1)) > kMediaProgressW - 1) {
        m_slider->MoveTo(kMediaProgressX + kMediaProgressW, kMediaProgressY);
        m_indicator_w = kMediaProgressW + 1;
        hmi_wrapper_igdt_set_group_width(kGroupProgressFg, static_cast<int16_t>(m_indicator_w));
        return;
    } else {
        m_slider->MoveTo(x, kMediaProgressY);
        x -= kMediaProgressX;
    }
    m_indicator_w = x;
    hmi_wrapper_igdt_set_group_width(kGroupProgressFg, static_cast<int16_t>(m_indicator_w));
}

// 0x0006f27c VMediaMainOverview::OnProgressbarPress
void VMediaMainOverview::OnProgressbarPress(Item*, int32_t x, int32_t) {
    m_indicator_btn->SetState(1);
    const int channel = ActualChannel();
    if (channel == kChBt) {
        VBTProxy* bt = VBTProxy::Instance();
        const uint8_t flags = bt->GetState().player_flags;
        if (flags & 0x40) bt->SendCommand(BtMakeCommand(0x19));
        else if (flags & 0x80) bt->SendCommand(BtMakeCommand(0x18));
    } else {
        const uint8_t status = VMediaProxy::Instance()->GetPlayMode();
        if (status == '`' || status == 'p') {
            if (channel == kChIpod) {
                VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, true);
            } else if (channel == kChUsb || channel == kChSd) {
                VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
            }
        }
    }
    if (strcmp(m_data.elapsed_text, "--:-- ") == 0) return;
    if (strcmp(m_data.remaining_text, "--:--") == 0) return;
    m_seeking = 1;
    if (channel != kChBt) {
        if (channel != kChIpod || m_ipod_seek_lock == 0) SeekToX(x, false);
    }
    m_seek_ballache = VMediaProxy::Instance()->GetPendingBallacheIndex();
    MoveIndicator(x);
}

// 0x0006f60c VMediaMainOverview::OnProgressbarMove
void VMediaMainOverview::OnProgressbarMove(Item*, int32_t x, int32_t) {
    if (!m_seeking || m_seek_blocked) return;
    m_indicator_btn->SetState(1);
    const int channel = ActualChannel();
    if (strcmp(m_data.elapsed_text, "--:-- ") == 0 || strcmp(m_data.remaining_text, "--:--") == 0) return;
    if (channel != kChBt) {
        if (channel != kChIpod || m_ipod_seek_lock == 0) SeekToX(x, false);
    }
    MoveIndicator(x);
}

// 0x0006effc VMediaMainOverview::OnProgressbarRelease
void VMediaMainOverview::OnProgressbarRelease(Item*, int32_t x, int32_t) {
    if (IsPowerRestricted()) {
        VDisplayProxy::Instance()->ShowPopPage(kPopRestricted);
        return;
    }
    m_indicator_btn->SetState(0);
    if (!m_seeking || m_seek_blocked) {
        m_seek_blocked = 0;
        m_seeking = 0;
        m_slider->SetLocked(false);
        return;
    }
    const int channel = ActualChannel();
    if (channel == kChBt) {
        VPageManager::Instance()->SetPopupMessage(0xe);
        m_seeking = 0;
        VDisplayProxy::Instance()->ShowPopPage(0x16);
        return;
    }
    if (strcmp(m_data.elapsed_text, "--:-- ") == 0 || strcmp(m_data.remaining_text, "--:--") == 0) {
        m_seeking = 0;
    } else if (channel != kChIpod || m_ipod_seek_lock == 0) {
        SeekToX(x, true);
        m_seeking = 0;
    } else {
        m_seeking = 0;
    }
    if (channel == kChIpod && m_ipod_seek_lock != 0) {
        VDisplayProxy::Instance()->ShowPopPage(0x16);
        return;
    }
    VMediaProxy::Instance()->pauseRelease();
    if (!m_play_state) {
        VMediaProxy::Instance()->OnPlayOpera(0);
        m_play_state = 1;
    }
}

// 0x0006bce8 VMediaMainOverview::OnIndicatorStartSlider
void VMediaMainOverview::OnIndicatorStartSlider(Item*, int32_t, int32_t) {
    const int channel = ActualChannel();
    if (channel == kChBt) {
        VBTProxy* bt = VBTProxy::Instance();
        const uint8_t flags = bt->GetState().player_flags;
        if (flags & 0x40) bt->SendCommand(BtMakeCommand(0x19));
        else if (flags & 0x80) bt->SendCommand(BtMakeCommand(0x18));
    } else {
        const uint8_t status = VMediaProxy::Instance()->GetPlayMode();
        if (status == '`' || status == 'p') {
            if (channel == kChIpod) {
                VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, true);
            } else if (channel == kChUsb || channel == kChSd) {
                VMediaProxy::Instance()->ControlHMIPlayMode(1, 1, false);
            }
        }
    }
    if (strcmp(m_data.elapsed_text, "--:-- ") == 0) return;
    if (strcmp(m_data.remaining_text, "--:--") != 0) m_seeking = 1;
}

// 0x0006f1b8 VMediaMainOverview::OnIndicatorSlider
void VMediaMainOverview::OnIndicatorSlider(Item*, int32_t x, int32_t) {
    if (!m_seeking || m_seek_blocked) return;
    const int channel = ActualChannel();
    if (strcmp(m_data.elapsed_text, "--:-- ") == 0 || strcmp(m_data.remaining_text, "--:--") == 0) return;
    if (channel != kChBt) {
        if (channel != kChIpod || m_ipod_seek_lock == 0) SeekToX(x, false);
    }
    MoveIndicator(x);
}

// 0x0006f408 VMediaMainOverview::OnIndicatorendSlider
void VMediaMainOverview::OnIndicatorendSlider(Item*, int32_t x, int32_t) {
    if (!m_seeking || m_seek_blocked) {
        m_seek_blocked = 0;
        m_seeking = 0;
        m_slider->SetLocked(false);
        return;
    }
    const int channel = ActualChannel();
    m_indicator_btn->SetState(0);
    if (channel == kChBt) {
        VPageManager::Instance()->SetPopupMessage(0xe);
        m_seeking = 0;
        VDisplayProxy::Instance()->ShowPopPage(0x16);
    } else {
        const bool no_time =
            strcmp(m_data.elapsed_text, "--:-- ") == 0 || strcmp(m_data.remaining_text, "--:--") == 0;
        if (!no_time && (channel != kChIpod || m_ipod_seek_lock == 0)) SeekToX(x, true);
        m_seeking = 0;
        if (channel == kChIpod && m_ipod_seek_lock != 0) {
            VDisplayProxy::Instance()->ShowPopPage(0x16);
        } else {
            VMediaProxy::Instance()->pauseRelease();
            if (!m_play_state) {
                VMediaProxy::Instance()->OnPlayOpera(0);
                m_play_state = 1;
            }
        }
    }
    MoveIndicator(x);
}

// The time at touch x, shown and (send) sent as a direct seek.
// 0x0006e19c VMediaMainOverview::SeekToX (name ours)
void VMediaMainOverview::SeekToX(int x, bool send) {
    const int total = m_data.total_h * 3600 + m_data.total_m * 60 + m_data.total_s;
    const uint32_t target = MediaSeekSeconds(x, total);
    if (send) VMediaProxy::Instance()->OnDirectSeekOpera(target);
    m_data.elapsed_h = static_cast<int32_t>(target / 3600);
    m_data.elapsed_m = static_cast<int32_t>((target % 3600) / 60);
    m_data.elapsed_s = static_cast<int32_t>(target % 60);
    FormatMediaElapsedText(m_data.elapsed_h, m_data.elapsed_m, m_data.elapsed_s, m_data.elapsed_text,
                           sizeof(m_data.elapsed_text));
    hmi_wrapper_igdt_set_text_tabular_ascii(kTextElapsed, m_data.elapsed_text);
    int rem_h = 0;
    int rem_m = 0;
    FormatMediaRemainingText(total, static_cast<int>(target), m_data.remaining_text, sizeof(m_data.remaining_text),
                             &rem_h, &rem_m);
    hmi_wrapper_igdt_set_text_tabular_ascii(kTextRemaining, m_data.remaining_text);
    VMediaProxy::Instance()->SetPlayTimeElapsed(target);
    SetRemainingTimeX(rem_h, rem_m);
}

// Clears the time texts, the bar and the track text (both clear branches of
// DisplayUptateForShortPressPreviousOrNext). Name is ours.
void VMediaMainOverview::ClearTimeTexts(bool next) {
    hmi_wrapper_igdt_set_branch(kBranchPlaying, 0);
    snprintf(m_data.elapsed_text, sizeof(m_data.elapsed_text), "--:-- ");
    const bool live = next && ActualChannel() == kChIpod && VMediaProxy::Instance()->GetState().same_file_check &&
                      !m_data.position_valid;
    strcpy(m_data.remaining_text, live ? IpodLiveText() : "--:--");
    m_indicator_w = 0;
    hmi_wrapper_igdt_set_group_width(kGroupProgressFg, 0);
    m_slider->MoveTo(kMediaProgressX, kMediaProgressY);
    hmi_wrapper_igdt_set_text_utf8(kTextElapsed, m_data.elapsed_text);
    hmi_wrapper_igdt_set_text_utf8(kTextRemaining, m_data.remaining_text);
    if (ActualChannel() != kChBt) hmi_wrapper_igdt_set_branch(kBranchInfo, 10);
    // Stock zeroes +0x9c..+0x6eb: the tag lengths and texts.
    m_data.title_len = 0;
    m_data.album_len = 0;
    m_data.artist_len = 0;
    memset(m_data.title, 0, sizeof(m_data.title));
    memset(m_data.album, 0, sizeof(m_data.album));
    memset(m_data.artist, 0, sizeof(m_data.artist));
    m_data.elapsed_h = m_data.elapsed_m = m_data.elapsed_s = 0;
    m_data.total_h = m_data.total_m = m_data.total_s = 0;
    VMediaProxy::Instance()->SetPlayTimeElapsed(0);
}

// Stock spells it "DisplayUptate..." in its log lines.
// 0x0006a214 VMediaMainOverview::DisplayUpdateForShortPressPreviousOrNext
void VMediaMainOverview::DisplayUpdateForShortPressPreviousOrNext(int next) {
    const int elapsed = m_data.elapsed_h * 3600 + m_data.elapsed_m * 60 + m_data.elapsed_s;
    if (next || elapsed < 3) {
        ClearTimeTexts(next != 0);
        return;
    }
    // Previous after 3 s restarts the track: 0:00 and the full remaining time.
    m_data.elapsed_h = m_data.elapsed_m = m_data.elapsed_s = 0;
    FormatMediaElapsedText(0, 0, 0, m_data.elapsed_text, sizeof(m_data.elapsed_text));
    hmi_wrapper_igdt_set_text_tabular_ascii(kTextElapsed, m_data.elapsed_text);
    VMediaProxy::Instance()->SetPlayTimeElapsed(0);
    const int total = m_data.total_h * 3600 + m_data.total_m * 60 + m_data.total_s;
    FormatMediaRemainingText(total, 0, m_data.remaining_text, sizeof(m_data.remaining_text), 0, 0);
    hmi_wrapper_igdt_set_text_tabular_ascii(kTextRemaining, m_data.remaining_text);
    m_indicator_w = 0;
    hmi_wrapper_igdt_set_group_width(kGroupProgressFg, 0);
    m_slider->MoveTo(kMediaProgressX, kMediaProgressY);
}

// 0x0006dcb8 VMediaMainOverview::OnRefreshScreen
void VMediaMainOverview::OnRefreshScreen() {
    const int channel = ActualChannel();
    if (m_loading_countdown < 1) return;
    if (m_loading->IsActive()) return;
    if (channel < kChUsb || channel > kChSd) return;
    if (--m_loading_countdown != 0) return;
    if (m_channel == channel) {
        m_loading->SetActive(true);
        hmi_wrapper_igdt_set_branch(kBranchInfo, 4);
    }
}

// 0x0006f800 VMediaMainOverview::SlotPeriodicRefreshTimerOut
void VMediaMainOverview::SlotPeriodicRefreshTimerOut() {
    const int mute = VAudioProxy::Instance()->GetMuteStatus();
    const int channel = ActualChannel();
    if (m_mute_status != mute) {
        if (mute == 1) {
            if (!IsPowerRestricted()) hmi_wrapper_igdt_set_branch(kBranchMute, 0);
            if (m_playback_started) {
                if (!IsCtrlBarBtnGlow()) {
                    if ((channel == kChBt && !VBTProxy::Instance()->GetState().avrcp) ||
                        IsIpodStatus0() || channel == 0x10 || channel == kChAux) {
                        m_plpa->SetState(2);
                    } else {
                        m_plpa->SetState(0);
                    }
                }
                SetPlayPauseButton(0, kStrPlay);
                m_play_state = 0;
            }
        } else {
            hmi_wrapper_igdt_set_branch(kBranchMute, 1);
            if (m_playback_started) {
                if (!IsCtrlBarBtnGlow()) {
                    if ((channel == kChBt && !VBTProxy::Instance()->GetState().avrcp) ||
                        IsIpodStatus0() || channel == 0x10 || channel == kChAux) {
                        m_plpa->SetState(2);
                    } else {
                        m_plpa->SetState(0);
                    }
                }
                if (channel == kChBt) {
                    UpdateBtPlayback();
                } else if (channel == 0x10) {
                    SetPlayPauseButton(0, kStrPlay);
                    m_play_state = 1;
                } else {
                    SetPlayPauseButton(1, kStrPause);
                    m_play_state = 1;
                }
            }
        }
        m_mute_status = mute;
    }
    if (m_pushup_shown == g_pushupShown) return;
    m_pushup->SetPushUpVisible(g_pushupShown != 0);
    m_pushup_shown = g_pushupShown;
}

// 0x0006dedc VMediaMainOverview::StartQTimer
void VMediaMainOverview::StartQTimer(QTimer* timer, int ms) {
    if (!timer) return;
    if (timer->isActive()) timer->stop();
    timer->start(ms);
}

// 0x0006df1c VMediaMainOverview::StopQTimer
void VMediaMainOverview::StopQTimer(QTimer* timer) {
    if (!timer || !timer->isActive()) return;
    timer->stop();
}

// Keys 7 / 8 of IgdtKeyHandler.
// 0x000698ac MediaMainTuneKey (name ours)
static void MediaMainTuneKey(VMediaMainOverview* page, uint32_t disabled, int key) {
    if (key != 7 && key != 8) return;
    if (!page->IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScreen)) return;
        if (!VDisplayProxy::Instance()->IsPopupStackClear()) return;
    }
    if (disabled & kDisBrowse) return;
    if (g_pushupShown) return;
    VMediaProxy::Instance()->OnNotifyLanguage();
    VDisplayProxy::Instance()->PushPage(kScrMediaBrowse);
}

// 0x0006992c VMediaMainOverview::IgdtKeyHandler
unsigned VMediaMainOverview::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    const int code = ev->code;
    const int key = code >> 8;
    VMediaMainOverview* page = dynamic_cast<VMediaMainOverview*>(VPageManager::Instance()->FindPage(kScreen));
    if (key == 7 || key == 8) {
        if (page) MediaMainTuneKey(page, page->m_disabled, key);
        hmi_wrapper_igdt_release_key(static_cast<uint8_t>(key));
    }
    if (key != 2 || static_cast<unsigned>((code & 0xf) - 4) > 6) return 0;
    if (!g_pushupShown || !page) return 0;
    page->m_pushup->SetPushUpVisible(false);
    g_pushupShown = 0;
    VPageManager::Instance()->RemovePagesAboveScreen(kScreen);
    VDisplayProxy::Instance()->InsertPage(2);
    return 0;
}
