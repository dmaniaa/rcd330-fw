// Stock source: display/page/tuner/vtunermainpage.cpp
#include "display/page/tuner/vtunermainpage.h"

#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vlpushupctrl.h"
#include "display/controls/controlparts/vmultitextctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/controls/controlparts/vtunerpresetsbar.h"
#include "display/page/tuner/vtunerdata.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/tuner/tuner_band_flag.h"
#include "display/page/tuner/tuner_format.h"
#include "service/osal/osal_api.h"

using STDPlusLogicalControlLibrary::ComplexControl;
using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::Item;
using STDPlusLogicalControlLibrary::ItemBase;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::Slider;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VDynamicItem;
using STDPlusLogicalControlLibrary::VlpushupCtrl;

namespace {

const char kFile[] = "display/page/tuner/vtunermainpage.cpp";
const uint8_t kScreen = 0xf9;
const uint32_t kTagControlBar = 0x1001020;

const int kFastTimerMs = 30;
const int kShowTimerMs = 10000;

// Hard keys (VKeyDriver codes) and their IGDT states.
const int kKeyRadio = 1;
const int kKeyVoice = 3;
const int kKeyTunePush = 6;
const int kKeyTuneUp = 7;
const int kKeyTuneDown = 8;
const int kKeyApp = 10;

const uint8_t kPlatformLowline = 2;
const int kAudioModeNoBandKey1 = 0x0e;
const int kAudioModeNoBandKey2 = 0x11;

// 0x00969aa4: set by the knob and the tune-bar timeout; read by Start /
// Resume and the tune slider slots (Task 6c / 6d). Name is ours.
uint8_t g_tunerKnobUsed = 0;

void LogNull(const char* what, const char* func, int line) {
    log_simple("ERROR", " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func, line);
    printlog(3, "ERROR", kFile, func, line, " ==== HMI ==== ERROR: The pointer: %s == NULL !! (%s ->: %d)", what, func,
             line);
}

bool IsReleaseState(int state) {
    return state == 4 || state == 6 || state == 8 || state == 10;
}

// 0x0011d920 IsTunerSeeking
// Name is ours: tuner state 2 / 3.
bool IsTunerSeeking() {
    const uint8_t s = VAMFMProxy::Instance()->GetTunerState();
    return (uint8_t)(s - 2) < 2;
}

// 0x0011d944 StopTunerSeek
// Name is ours.
bool StopTunerSeek() {
    if (!IsTunerSeeking()) return false;
    VAMFMProxy::Instance()->OnSeekStopOpera();
    return true;
}

// 0x0011d988 IsTunerScanning
// Name is ours: tuner state 6, 7 or 8.
bool IsTunerScanning() {
    const uint8_t s = VAMFMProxy::Instance()->GetTunerState();
    return s == 6 || s == 7 || s == 8;
}

// 0x0011d9b8 StopTunerScan
// Name is ours.
bool StopTunerScan() {
    if (!IsTunerScanning()) return false;
    VAMFMProxy::Instance()->OnScanStopOpera();
    return true;
}

// 0x0011d9d8 StopTunerSeekScan
// Name is ours: true when a seek or scan was stopped.
bool StopTunerSeekScan() {
    if (StopTunerSeek()) return true;
    return StopTunerScan();
}

// The knob acts while the page is active, or while it is in the stack with
// no popup over it.
bool KnobPermitted(const VTunerMainPage* page) {
    if (page->IsActive()) return true;
    return VPageManager::Instance()->IsScreenInStack(kScreen) && VDisplayProxy::Instance()->IsPopupStackClear();
}

} // namespace

namespace {

// The 24 IGDT colours the impl ctor tints by region / platform.
const uint32_t kTintTags[] = {0x421066b1, 0x421066b4, 0x421066b7, 0x421066ba, 0x421066bd, 0x421066d4,
                              0x421066d7, 0x421066da, 0x421066dd, 0x421066e0, 0x421066f7, 0x421066fa,
                              0x421066fd, 0x42106700, 0x42106703, 0x42106726, 0x42100211, 0x42100212,
                              0x42100213, 0x421067a2, 0x421067a3, 0x42106705, 0x42106706, 0x42106707};
const uint32_t kTintRegion2Platform1 = 0xffc00010;
const uint32_t kTintRegion2 = 0xff1e5aff;
const uint32_t kTintDefault = 0xffe6be00;

const int kFreshTimerMs = 32;

void SetGlow(IgdtButton* button, uint32_t l, uint32_t c, uint32_t r) {
    IgdtTextItem* text = button->GetTextItem(0);
    if (text) text->SetGlowIds(l, c, r);
}

// A control-bar button: glow, label, SigClicked -> slot.
void InitControlBarButton(IgdtButton* button, uint32_t str_id, VTunerMainPage* page, const char* slot,
                          const char* what, int line) {
    if (!button) {
        LogNull(what, "VTunerMainPageImpl_", line);
        return;
    }
    SetGlow(button, 0x4210022f, 0x42100230, 0x42100231);
    button->SetText(0, str_id);
    QObject::connect(button, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page, slot);
}

// A push-up row: label, glow, SigClicked -> slot.
void InitPushUpButton(ItemBase* item, uint32_t str_id, VTunerMainPage* page, const char* slot, int line) {
    IgdtButton* button = dynamic_cast<IgdtButton*>(item);
    if (!button) {
        LogNull("pTemp", "VTunerMainPageImpl_", line);
        return;
    }
    button->SetText(0, str_id);
    IgdtTextItem* text = button->GetTextItem(0);
    if (!text) {
        LogNull("pTextTemp", "VTunerMainPageImpl_", line + 4);
    } else {
        text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
    QObject::connect(button, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page, slot);
}

// 0x0011dce0 CreateButton
// Name from the log string. A button on `tag` placed at the element rect of
// rect_tag (tag when 0), with an optional label and SigClicked slot.
// The label is a QString pointer in stock, set through IgdtButton vtable
// +0xb0 (0x002cdcbc, SetText(idx, QString) -> text item +0x10); ours takes
// the UTF-8 overload that stands in for it. No caller passes a label.
IgdtButton* CreateButton(ComplexControl* parent, uint32_t tag, uint32_t rect_tag, int form, const char* text,
                         const char* slot) {
    if (rect_tag == 0) rect_tag = tag;
    int x = 0, y = 0, w = -1, h = -1;
    ControlCreator::GetElementRect(ControlCreator::GetElementRoot(kScreen, rect_tag), &x, &y, &w, &h);
    IgdtButton* button = ControlCreator::CreateButton(parent, kScreen, tag, x, y, w, h, form);
    if (!button) {
        LogNull("pBtn", "CreateButton", 0x182);
        return 0;
    }
    if (text) button->SetText(0, text);
    if (slot) QObject::connect(button, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), parent, slot);
    return button;
}

} // namespace

// 0x0012411c VTunerMainPageImpl_::VTunerMainPageImpl_
VTunerMainPageImpl_::VTunerMainPageImpl_(VTunerMainPage* page)
    : m_page(page),
      m_flag4c(0),
      m_step_count(0),
      m_flagf2(0),
      m_station_dirty(0),
      m_presets_dirty(0),
      m_valf8(-1),
      m_valfc(-1),
      m_pControlBar(0),
      m_pTuneBar(0),
      m_pControlBarBand(0),
      m_pControlBarSend(0),
      m_pControlBarManu(0),
      m_pControlBarSetup(0),
      m_pTuneDown(0),
      m_pTuneUp(0),
      m_pTuneIndiBtn(0),
      m_pTuneIndi(0),
      m_pPrev(0),
      m_pNext(0),
      m_pStationText(0),
      m_pRadioText(0),
      m_pPresets(0),
      m_pPushUp(0),
      m_has_station(0),
      m_flag14d(0),
      m_updating(0),
      m_resumed(0),
      m_flag151(1) {
    TunerBandFlagReset();  // stock zeroes +0x14f
    memset(m_station, 0, sizeof(m_station));
    memset(m_presets, 0, sizeof(m_presets));
    memset(m_presets_shown, 0, sizeof(m_presets_shown));
    memset(m_band_limits, 0, sizeof(m_band_limits));

    uint32_t tint = kTintDefault;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        tint = VPowerProxy::Instance()->GetPlatformType() == 1 ? kTintRegion2Platform1 : kTintRegion2;
    }
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(page, kScreen, 0x40102d5c, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateComposite(page, kScreen, 0x40100136, 0, 0x182, 800, 0x5e, 1);
    m_pControlBarBand = ControlCreator::CreateSelectButton(page, kScreen, 0x40102dda, 0, 0x18c, 0x84, 0x54, 3);
    m_pControlBarSend = ControlCreator::CreateButton(page, kScreen, 0x40102ddc, 0x84, 0x18c, 0x79, 0x54, 3);
    m_pControlBarManu = ControlCreator::CreateButton(page, kScreen, 0x40102dde, 0xfd, 0x18c, 0x79, 0x54, 3);
    m_pControlBarSetup = ControlCreator::CreateButton(page, kScreen, 0x40102de0, 0x176, 0x18c, 0x1aa, 0x54, 3);
    InitControlBarButton(m_pControlBarBand, 0x1a4be, page, SLOT(OnControlBarBandClicked()), "m_pControlBarBand",
                         0x297);
    InitControlBarButton(m_pControlBarSend, 0x1a4fe, page, SLOT(OnControlBarStationListClicked()),
                         "m_pControlBarSend", 0x29d);
    InitControlBarButton(m_pControlBarManu, 0x1a4de, page, SLOT(OnControlBarManuClicked()), "m_pControlBarManu",
                         0x2a3);
    InitControlBarButton(m_pControlBarSetup, 0x1a4ef, page, SLOT(OnControlBarSetupClicked()), "m_pControlBarSetup",
                         0x2a9);

    // FM / AM push-up: two rows in a static list over a background.
    ItemContainer rows;
    rows.push_back(ControlCreator::CreateButton(page, kScreen, 0x40102ded, 0x10, 0x113, 0x117, 0x3d, 0));
    rows.push_back(ControlCreator::CreateButton(page, kScreen, 0x40102df0, 0x10, 0x150, 0x117, 0x3d, 0));
    InitPushUpButton(rows[0], 0x22e, page, SLOT(OnPushUpFMClicked()), 0x2c3);
    InitPushUpButton(rows[1], 0x22b, page, SLOT(OnPushUpAMClicked()), 0x2cf);
    ControlCreator::CreateComposite(page, kScreen, 0x40102df3, 0x15, 0x14d, 0x10d, 3, 1);
    CompositeItem* push_up_bg = ControlCreator::CreateComposite(kScreen, 0x40102deb, 5, 0x108, 0x12d, 0x8f, 3);
    // STOCK-QUIRK: stock reads rows[0]'s height without a NULL check.
    const int32_t row_h = rows[0] ? rows[0]->GetHeight() : 0;
    StaticList* push_up_list = new StaticList(0x10, 0x113, 0x117, 0x7a, rows, 0, 0x40102dec, 0, row_h, 0);
    m_pPushUp = new VlpushupCtrl(0x1001027, 0x100002, push_up_bg, push_up_list);
    page->AddChild(m_pPushUp);
    QObject::connect(m_pPushUp, SIGNAL(SigVisibilityChanged(Item*)), page, SLOT(OnPushUpCtrlVisibilityChanged(Item*)));

    m_pControlBar = ControlCreator::CreateDynamicItem(page, kScreen, kTagControlBar);
    if (!m_pControlBar) {
        LogNull("m_pControlBar", "VTunerMainPageImpl_", 0x2f3);
    } else {
        m_pControlBar->SetDynIndex(0);
    }
    m_pTuneBar = ControlCreator::CreateDynamicItem(page, kScreen, 0x430002da);
    if (!m_pTuneBar) {
        LogNull("m_pTuneBar", "VTunerMainPageImpl_", 0x2f8);
    } else {
        m_pTuneBar->SetDynIndex(0);
    }

    // Manual tune slider: its knob button (no parent) and the slider.
    m_pTuneIndiBtn = CreateButton(0, 0x40102de8, 0, 0, 0, 0);
    if (!m_pTuneIndiBtn) {
        LogNull("m_pTuneIndiBtn", "VTunerMainPageImpl_", 0x310);
    } else {
        QObject::connect(m_pTuneIndiBtn, SIGNAL(SigPress(Item*, int32_t, int32_t)), page, SLOT(OnTuneBtnPress()));
        QObject::connect(m_pTuneIndiBtn, SIGNAL(SigRelease(Item*, int32_t, int32_t, int32_t)), page,
                         SLOT(OnTuneBtnRelease()));
        m_pTuneIndi = new Slider(m_pTuneIndiBtn, m_pTuneIndiBtn->GetTouchId(), 0, 0x18c, 0, 0);
        m_pTuneIndiBtn->SetTouchArea(0x193, 0x18c, 6, 0x54);
        if (!m_pTuneIndi) {
            LogNull("m_pTuneIndi", "VTunerMainPageImpl_", 800);
        } else {
            page->AddChild(m_pTuneIndi);
            QObject::connect(m_pTuneIndi, SIGNAL(SigValueChanged(int32_t, int32_t)), page,
                             SLOT(OnTuneValueChanged(int32_t)));
            QObject::connect(m_pTuneIndi, SIGNAL(SigStartSliding(Item*, int32_t, int32_t)), page,
                             SLOT(OnTuneSlidingIndiClicked()));
            QObject::connect(m_pTuneIndi, SIGNAL(SigEndSliding(Item*, int32_t, int32_t)), page,
                             SLOT(OnTuneSlidingEnd(Item*, int32_t)));
        }
    }

    // Stock CreateButtons table: tune down / up and prev, all OnTuneClicked.
    m_pTuneDown = CreateButton(page, 0x40102de4, 0x40102de5, 3, 0, SLOT(OnTuneClicked(Item*)));
    m_pTuneUp = CreateButton(page, 0x40102de6, 0x40102de7, 3, 0, SLOT(OnTuneClicked(Item*)));
    m_pPrev = CreateButton(page, 0x40102dc0, 0x40102dc1, 3, 0, SLOT(OnTuneClicked(Item*)));

    // STOCK-QUIRK: stock uses the next button without a NULL check here.
    m_pNext = ControlCreator::CreateSelectButton(page, kScreen, 0x40102dcc, 0x2c6, 0x2a, 0x4d, 0x4d, 3);
    IgdtTextItem* next_text = m_pNext ? m_pNext->GetTextItem(0) : 0;
    if (!next_text) {
        LogNull("pTextTemp", "VTunerMainPageImpl_", 0x344);
    } else {
        m_pNext->SetTextColor(0xffe6be00, 0x66666666);
        next_text->SetText(0x1a343u);
        next_text->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        QObject::connect(m_pNext, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), page,
                         SLOT(OnTuneClicked(Item*)));
    }

    IgdtButton* const tune_buttons[] = {m_pPrev, m_pNext, m_pTuneDown, m_pTuneUp};
    for (size_t i = 0; i < sizeof(tune_buttons) / sizeof(tune_buttons[0]); ++i) {
        if (!tune_buttons[i]) {
            LogNull("arrTuneBtns[i]", "VTunerMainPageImpl_", 0x360);
            continue;
        }
        QObject::connect(tune_buttons[i], SIGNAL(SigPress(Item*, int32_t, int32_t)), page, SLOT(OnTunePress(Item*)));
        QObject::connect(tune_buttons[i], SIGNAL(SigLeave(Item*, int32_t, int32_t)), page, SLOT(OnTuneLeave(Item*)));
        QObject::connect(tune_buttons[i], SIGNAL(SigLongPress(Item*, int32_t, int32_t)), page,
                         SLOT(OnTuneLongPress(Item*)));
    }

    ShowScan(false);

    m_pStationText = ControlCreator::CreateTextItem(page, kScreen, 0x45100cc1);
    m_pRadioText = ControlCreator::CreateMultiText(page, kScreen, 0x40102d9b);
    m_pPresets = ControlCreator::CreateTunerPresetsBar(page, kScreen, 0x40102d9c, 0x40102dbe);
    if (!m_pPresets) {
        LogNull("m_pPresets", "VTunerMainPageImpl_", 0x373);
    } else {
        QObject::connect(m_pPresets, SIGNAL(SigBankIndexChanged(int32_t)), page, SLOT(OnBankIndexChanged(int32_t)));
        QObject::connect(m_pPresets, SIGNAL(SigBankSwitcherPress(Item*)), page, SLOT(OnBankSwitcherPress()));
        QObject::connect(m_pPresets, SIGNAL(SigPresetClicked(int32_t, int32_t, int32_t, int32_t)), page,
                         SLOT(OnPresetClicked(int32_t, int32_t, int32_t, int32_t)));
        QObject::connect(m_pPresets, SIGNAL(SigPresetLongPress(int32_t)), page, SLOT(OnPresetLongPress(int32_t)));
    }

    m_fast_timer.setInterval(kFastTimerMs);
    m_fast_timer.setSingleShot(true);
    QObject::connect(&m_fast_timer, SIGNAL(timeout()), page, SLOT(OnTuneFastTimeOut()));
    m_show_timer.setInterval(kShowTimerMs);
    QObject::connect(&m_show_timer, SIGNAL(timeout()), page, SLOT(OnTuneShowTimeOut()));
    m_fresh_timer.setInterval(kFreshTimerMs);
    m_fresh_timer.start();
    QObject::connect(&m_fresh_timer, SIGNAL(timeout()), page, SLOT(OnFreshInfoTimeOut()));

    // Lowline platform with coding bit +0x88: AM / FM is fixed to FM.
    if (VPowerProxy::Instance()->GetPlatformType() == kPlatformLowline &&
        VPowerProxy::Instance()->GetCodingFlag88() == 1) {
        VAMFMProxy::Instance()->OnGetSeekmodeOpera();
        VAMFMProxy::Instance()->OnStationListTypeOpera(0);
        VAudioProxy::Instance()->SetTargetPrimaryAudioChannel(1);
        VAudioProxy::Instance()->InsertAudioMode(1);
        m_flag151 = 0;
        if (!m_pControlBarBand) {
            LogNull("m_pControlBarBand", "VTunerMainPageImpl_", 0x394);
        } else {
            m_pControlBarBand->SetSelectIndex(3);
        }
    }
    VAMFMProxy::Instance()->GetBandLimits(m_band_limits);
    // Not ported: stock's NULL logs after operator new ("m_pPushUp" 0x2e7,
    // "st.pBtnInfo" 0x1bc); ours never sees a NULL from new.
}

namespace {

const uint8_t kGrpAmfmMsg = 0x6f;
const uint8_t kItemStatus = 0x3d;
const uint8_t kItemBandChanged = 0x3e;
const uint8_t kItemPresets = 0x3f;
const int kAudioModeFm = 1;
const int kAudioModeAm = 2;
const uint8_t kScrTunerScan = 0xdd;
const int kRegionMode2 = 2;
const uint32_t kStrPresetEmpty = 0x1aa5c;

uint16_t Le16(const uint8_t* p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

bool IsRegion2() {
    return VAppConnectProxy::Instance()->GetRegionMode() == kRegionMode2;
}

// VAMFMProxy band limits: FM min / max (+0, +2), AM min / max (+4, +6),
// FM step (+8).
uint16_t LimitWord(const uint8_t* limits, int i) {
    return Le16(limits + 2 * i);
}


// 0x0011da00 SliderPosToFreq
// Name is ours: the inverse of FreqToSliderPos, rounded down to the step.
// Region 2 FM with stock's two band plans (87.70 or 76.10 .. 107.90 MHz,
// the second only with a 0.20 MHz step) adds 10 kHz.
int SliderPosToFreq(int min, int max, int step, int pos, int len) {
    if (step == 0 || len == 0) return min;
    int add = 0;
    if (IsRegion2()) {
        VAMFMProxy* amfm = VAMFMProxy::Instance();
        uint8_t lim[kAmfmBandLimitsLen];
        amfm->GetBandLimits(lim);
        if (amfm->GetCurrBand() == 1 && LimitWord(lim, 1) == 10790 &&
            (LimitWord(lim, 0) == 8770 || (LimitWord(lim, 0) == 7610 && lim[8] == 20))) {
            add = 10;
        }
    }
    return step * ((min + pos * (max - min) / len) / step) + add;
}

// Presets bank (0..2) of a band (table 0x00413c80: bands 1..5 -> 1, 2, 0,
// 1, 2; band 0 and anything else -> 0).
const int kBandBank[5] = {1, 2, 0, 1, 2};

int BankForBand(uint8_t band) {
    const uint8_t b = (uint8_t)(band - 1);
    return b < 5 ? kBandBank[b] : 0;
}

// Stock compares the slot's Item* with the button's Item base (+0x18).
Item* AsItem(IgdtButton* button) {
    return button;
}

const uint8_t kScrTunerSetup = 0xfa;
const uint8_t kScrStationList = 0xfb;

} // namespace

// Slider position -> frequency on the band side of the station copy
// (FM limits +0x100/+0x102/step +0x108, AM +0x104/+0x106/step +0x109).
// Part of 0x0012096c / 0x001212e8; name is ours.
uint16_t VTunerMainPageImpl_::SliderPosToFreqForBand(int pos) const {
    const bool fm = m_station[kAmfmStatusBand] < 3;
    const uint8_t* lim = m_band_limits + (fm ? 0 : 4);
    const uint8_t step = m_band_limits[fm ? 8 : 9];
    return (uint16_t)SliderPosToFreq(Le16(lim), Le16(lim + 2), step, pos, m_pTuneIndi->GetAxisRange(0));
}

// Region 2 shows the PS in place of the frequency; the other regions show
// the frequency with the PS (FM) in the radio text.
// 0x0012226c VTunerMainPageImpl_::UpdateStationInfo
void VTunerMainPageImpl_::UpdateStationInfo() {
    if (IsDrawingLocked()) return;
    if (!m_pStationText) {
        LogNull("m_pStationName", "UpdateStationInfo", 0x55e);
        return;
    }
    const int language = VDisplayProxy::Instance()->GetLanguage();
    const uint8_t band = m_station[kAmfmStatusBand];
    char text[16];
    if (!IsRegion2()) {
        if (band > 2) {
            if (!m_pRadioText) {
                LogNull("m_pRadioText", "UpdateStationInfo", 0x5b7);
            } else {
                m_pRadioText->SetText("", 0);
            }
        }
        // Stock clamps the copy in place (band 0 to 10800, band 3 to 1602).
        const uint16_t freq = ClampTunerFreq(band, Le16(m_station));
        m_station[0] = (uint8_t)freq;
        m_station[1] = (uint8_t)(freq >> 8);
        FormatTunerFreqForLanguage(band, freq, language, text);
        m_pStationText->SetText(text, 1);
        if (band > 2) return;
        char ps[9];
        TunerPsText(m_station + kAmfmStatusPs, ps);
        if (!m_pRadioText) {
            LogNull("m_pRadioText", "UpdateStationInfo", ps[0] ? 0x59e : 0x5af);
            return;
        }
        m_pRadioText->SetText(ps, 0);
        return;
    }
    if (m_station[kAmfmStatusPs] == 0) {
        FormatTunerFreqForLanguage(band, Le16(m_station), language, text);
        m_pStationText->SetText(text, 1);
    } else {
        char ps[9];
        TunerPsText(m_station + kAmfmStatusPs, ps);
        m_pStationText->SetText(ps, 1);
    }
    if (!m_pRadioText) {
        LogNull("m_pRadioText", "UpdateStationInfo", 0x586);
        return;
    }
    m_pRadioText->SetText("", 0);
}

// Band button and presets bank from the band (table 0x00413c80: bands 1..5
// -> 1, 2, 0, 1, 2; FM adds 3), the active preset, and (when the presets
// copy is new) the 15 preset texts of the band side.
// 0x001232e4 VTunerMainPageImpl_::UpdatePresetsInfo
void VTunerMainPageImpl_::UpdatePresetsInfo() {
    if (IsDrawingLocked()) return;
    const uint8_t band = m_station[kAmfmStatusBand];
    m_updating = 1;
    const int index = BankForBand(band) + (band < 3 ? 3 : 0);
    if (!m_pControlBarBand) {
        LogNull("m_pControlBarBand", "UpdatePresetsInfo", 0x5dd);
    } else {
        m_pControlBarBand->SetSelectIndex(index);
    }
    if (!m_pPresets) {
        LogNull("m_pPresets", "UpdatePresetsInfo", 0x5e1);
        m_updating = 0;
        return;
    }
    const uint8_t preset = (uint8_t)(m_station[kAmfmStatusPreset] - 1);
    if (preset < 5) {
        m_pPresets->SetPresetActive(preset + (index * 5) % 15, true);
    } else {
        m_pPresets->ClearPresetActive();
    }
    if (m_presets_dirty) {
        const int am = m_station[kAmfmStatusBand] > 2 ? 1 : 0;
        if (am != m_valfc) {
            memset(m_presets_shown, 0, sizeof(m_presets_shown));
            m_valfc = am;
        }
        const int language = VDisplayProxy::Instance()->GetLanguage();
        for (int slot = 0; slot < kTunerPresetSlots; ++slot) {
            const uint8_t cur_band = m_station[kAmfmStatusBand];
            const int word = TunerPresetWord(cur_band, slot);
            const uint16_t freq = Le16(m_presets + word * 2);
            if (Le16(m_presets_shown + word * 2) == freq) continue;
            m_presets_shown[word * 2] = (uint8_t)freq;
            m_presets_shown[word * 2 + 1] = (uint8_t)(freq >> 8);
            char text[16];
            if (FormatTunerPresetText(cur_band, freq, language, text)) {
                m_pPresets->SetText(slot, text, 0);
            } else {
                m_pPresets->SetText(slot, kStrPresetEmpty);
            }
        }
    }
    m_pPresets->SetTunerIndex(index % 3);
    m_updating = 0;
}

// Next button: 0 "next", 1 scan icon, 2 the scan text (stop); prev hides
// while scanning.
void VTunerMainPageImpl_::ShowScan(bool scanning) {
    if (!m_pPrev) {
        LogNull("m_pPrev", "ShowScan", 0x419);
        return;
    }
    if (!m_pNext) {
        LogNull("m_pNext", "ShowScan", 0x41a);
        return;
    }
    if (!scanning) {
        m_pNext->SetSelectIndex(0);
        IgdtTextItem* text = m_pNext->GetTextItem(0);
        if (!text) {
            LogNull("m_pNext->GetTextItem(0)", "ShowScan", 0x452);
        } else {
            text->SetX(-1000);
        }
        m_pPrev->SetVisibility(true);
        return;
    }
    m_pPrev->SetVisibility(false);
    const int region = VDisplayProxy::Instance()->GetRegion();
    if (region == 0 || region == 2 || region == 3 || region == 4) {
        m_pNext->SetSelectIndex(1);
        return;
    }
    if (region == 0xff) {
        if (IsRegion2() || VDisplayProxy::Instance()->GetLanguage() == 0) {
            m_pNext->SetSelectIndex(1);
            return;
        }
    }
    IgdtTextItem* text = m_pNext->GetTextItem(0);
    if (!text) {
        // STOCK-QUIRK: stock logs and then calls SetColor on the NULL text.
        LogNull("m_pNext->GetTextItem(0)", "ShowScan", region == 0xff ? 0x435 : 0x441);
    } else {
        text->SetX(0x2d3);
        text->SetColor(0xffe6be00);
    }
    m_pNext->SetSelectIndex(2);
}

// Band side change: band button, tune bar branch and the slider range (by
// region and band limits).
void VTunerMainPageImpl_::UpdateBankChanging() {
    const int am = m_station[kAmfmStatusBand] > 2 ? 1 : 0;
    if (m_valf8 != -1 && am == m_valf8) return;
    m_valf8 = am;
    uint8_t limits[kAmfmBandLimitsLen];
    VAMFMProxy::Instance()->GetBandLimits(limits);
    const uint8_t curr = VAMFMProxy::Instance()->GetCurrBand();
    int len, base, bar_index, band_index;
    if (!am) {
        len = 0x1f2;
        base = 0x97;
        band_index = 3;
        bar_index = (IsRegion2() && curr == 1 && LimitWord(limits, 0) == 0x1dba && LimitWord(limits, 1) == 0x2a26 &&
                     limits[8] == 0x14)
                        ? 3
                        : 0;
    } else {
        len = 500;
        base = 0x96;
        band_index = 0;
        bar_index = (IsRegion2() && curr == 2 && LimitWord(limits, 2) == 0x212 && LimitWord(limits, 3) == 0x6ae) ? 2 : 1;
    }
    if (!m_pControlBarBand) {
        LogNull("m_pControlBarBand", "UpdateBankChanging", 0x514);
    } else {
        m_pControlBarBand->SetSelectIndex(band_index);
    }
    if (!m_pTuneBar) {
        LogNull("m_pTuneBar", "UpdateBankChanging", 0x518);
    } else {
        m_pTuneBar->SetDynIndex(bar_index);
    }
    if (!m_pTuneIndi) {
        LogNull("m_pTuneIndi", "UpdateBankChanging", 0x51c);
        return;
    }
    int32_t y = 0;
    m_pTuneIndi->GetRange(0, &y, 0, 0);
    // STOCK-QUIRK: stock reads the knob button's width without a NULL check.
    const int half = m_pTuneIndiBtn ? m_pTuneIndiBtn->GetWidth() >> 1 : 0;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (region == 1 || (region == 2 && curr == 2)) {
        m_pTuneIndi->SetRange(base - half - 6, y, len, 0);
    } else if (region == 2) {
        if (curr == 1 && LimitWord(limits, 0) == 0x2242 && LimitWord(limits, 1) == 0x2a26) {
            m_pTuneIndi->SetRange(base - half + 8, y, len - 0x10, 0);
        } else if (curr == 1 && LimitWord(limits, 0) == 0x1dba && LimitWord(limits, 1) == 0x2a26 &&
                   limits[8] == 0x14) {
            const int x = base - half - 5;
            qDebug(" set sliding regin adj_w:%d x:%d, y:%d, lenght:%d ", half, x, y, len);
            m_pTuneIndi->SetRange(x, y, len, 0);
        } else {
            m_pTuneIndi->SetRange(base - half + 5, y, len - 10, 0);
        }
    } else {
        m_pTuneIndi->SetRange(base - half, y, len, 0);
    }
}

// The tune slider follows the frequency (unless a seek started by the
// slider is still running).
void VTunerMainPageImpl_::UpdateFreqInfo() {
    if (m_flag14d && IsTunerSeeking()) return;
    m_flag14d = 0;
    if (!m_pTuneIndi) {
        LogNull("m_pTuneIndi", "UpdateFreqInfo", 0x646);
        return;
    }
    const int limit = m_station[kAmfmStatusBand] < 3 ? 0 : 2;
    const int min = (int16_t)LimitWord(m_band_limits, limit);
    const int max = (int16_t)LimitWord(m_band_limits, limit + 1);
    const int freq = (int16_t)Le16(m_station);
    m_pTuneIndi->SetAxisValue(0, FreqToSliderPos(min, max, freq, m_pTuneIndi->GetAxisRange(0)));
}

// 0x0012218c VTunerMainPage::VTunerMainPage
VTunerMainPage::VTunerMainPage() : m_pImpl_(0), m_flag6c(0) {
    TunerBandFlagPageCreated();
    m_pImpl_ = new VTunerMainPageImpl_(this);
}

// 0x0011de70 VTunerMainPage::~VTunerMainPage
VTunerMainPage::~VTunerMainPage() {
    delete m_pImpl_;
    TunerBandFlagPageDestroyed();
}

// Stock 0x0011df50 (no decompile export: returns 0xf9).
int VTunerMainPage::GetScreenId() const {
    return kScreen;
}

// Shared by Start, Resume and ReceiveMsg (inlined three times in stock).
// STOCK-QUIRK: stock compares the tuner state with the copy's state byte
// (+0x60) right after writing it, so both show-timer branches need state 1
// and state 2..5 at once and never run.
void VTunerMainPageImpl_::CopyStationInfo() {
    uint8_t st[kAmfmStatusLen];
    VTunerData::Instance()->GetStationInfo(st);
    // Stock then re-stores the frequency halfword when it is below 0x2a31,
    // which writes the same bytes again (omitted).
    memcpy(m_station, st, sizeof(st));
    const uint8_t state = st[kAmfmStatusState];
    if ((uint8_t)(state - 12) <= 1 && m_has_station) return;
    const uint8_t shown = m_station[kAmfmStatusState];
    const bool seeking = (uint8_t)(state - 2) < 2 || state == 4 || state == 5;
    const bool shown_seeking = (uint8_t)(shown - 2) < 2 || shown == 4 || shown == 5;
    if (shown == 1 && seeking) {
        m_show_timer.stop();
    } else if (state == 1 && shown_seeking && m_page->IsTuneBarShow() && g_tunerKnobUsed && m_pTuneIndiBtn &&
               m_pTuneIndiBtn->GetState() != 1) {
        m_show_timer.start();
    }
    m_station_dirty = 1;
}

bool VTunerMainPageImpl_::IsDrawingLocked() const {
    return VPowerProxy::Instance()->GetPlatformType() == kPlatformLowline &&
           VPowerProxy::Instance()->GetCodingFlag88() == 1 && m_flag151 == 0;
}

// Start / Resume: the station info and presets of VTunerData into the
// impl. Name is ours.
void VTunerMainPage::CopyTunerData() {
    m_pImpl_->m_has_station = 1;
    m_pImpl_->CopyStationInfo();
    VTunerData::Instance()->GetPresets(m_pImpl_->m_presets);
    m_pImpl_->m_presets_dirty = 1;
}

// 0x001201b4 VTunerMainPage::Start
void VTunerMainPage::Start() {
    SetActive(true);
    if (VTunerData::Instance()->HasStationInfo()) {
        if (!m_pImpl_) {
            LogNull("m_pImpl_", "Start", 0x6e2);
        } else {
            CopyTunerData();
            OnUpdating();
            m_pImpl_->UpdatePresetsInfo();
            m_pImpl_->UpdateStationInfo();
        }
    }
    VAMFMProxy::Instance()->SetTunerPageActive(1);
    VBasePage::Start();
}

// 0x0011df58 VTunerMainPage::Stop
void VTunerMainPage::Stop() {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "Stop", 0x6f9);
    } else {
        if (m_pImpl_->m_fast_timer.isActive()) m_pImpl_->m_fast_timer.stop();
        if (m_pImpl_->m_show_timer.isActive()) m_pImpl_->m_show_timer.stop();
        if (m_pImpl_->m_fresh_timer.isActive()) m_pImpl_->m_fresh_timer.stop();
    }
    VAMFMProxy::Instance()->SetTunerPageActive(0);
    VBasePage::Stop();
}

// Unless the page going above is a popup, the tuner page goes inactive:
// push-up and tune bar hidden.
// 0x0011e500 VTunerMainPage::Pause
void VTunerMainPage::Pause() {
    VBasePage::Pause();
    if (VPageManager::Instance()->IsPopupAboveTop()) return;
    VAMFMProxy::Instance()->SetTunerPageActive(0);
    HidePushUp();
    ShowManualTuneBar(false);
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "PushBack", 0x716);
        return;
    }
    m_pImpl_->m_resumed = 0;
}

// 0x0011ffdc VTunerMainPage::Resume
void VTunerMainPage::Resume() {
    m_flag6c = 0;
    VBasePage::Resume();
    VAMFMProxy::Instance()->SetTunerPageActive(1);
    if (!VTunerData::Instance()->HasStationInfo()) return;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "PopFront", 0x72a);
        return;
    }
    m_pImpl_->m_resumed = 1;
    CopyTunerData();
    OnUpdating();
}

// 0x0011e1bc VTunerMainPage::IsTuneBarShow
bool VTunerMainPage::IsTuneBarShow() const {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "IsTuneBarShow", 0x85f);
        return false;
    }
    if (!m_pImpl_->m_pControlBar) {
        LogNull("m_pImpl_->m_pControlBar", "IsTuneBarShow", 0x860);
        return false;
    }
    return m_pImpl_->m_pControlBar->Dynamic().GetDynIndex() == 1;
}

// 0x0011e280 VTunerMainPage::ShowManualTuneBar
void VTunerMainPage::ShowManualTuneBar(bool show) {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "ShowManualTuneBar", 0x869);
        return;
    }
    if (!m_pImpl_->m_pControlBar) {
        LogNull("m_pImpl_->m_pControlBar", "ShowManualTuneBar", 0x86a);
        return;
    }
    if (show) {
        m_pImpl_->m_show_timer.start();
    } else {
        m_pImpl_->m_show_timer.stop();
    }
    m_pImpl_->m_pControlBar->SetDynIndex(show ? 1 : 0);
}

// 0x0011e378 VTunerMainPage::IsPushUpShow
bool VTunerMainPage::IsPushUpShow() const {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "IsPushUpShow", 0x87a);
        return false;
    }
    if (!m_pImpl_->m_pPushUp) {
        LogNull("m_pImpl_->m_pPushUp", "IsPushUpShow", 0x87b);
        return false;
    }
    return m_pImpl_->m_pPushUp->IsPushUpVisible();
}

// 0x0011e434 VTunerMainPage::HidePushUp
void VTunerMainPage::HidePushUp() {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "HidePushUp", 0x884);
        return;
    }
    if (!m_pImpl_->m_pPushUp) {
        LogNull("m_pImpl_->m_pPushUp", "HidePushUp", 0x885);
        return;
    }
    m_pImpl_->m_pPushUp->SetPushUpVisible(false);
    VAMFMProxy::Instance()->SetFlag3d(0);
}

// The band side switches with a seek-mode query, the station-list type and
// the primary audio channel (1 FM, 2 AM). The band is the impl's copy.
// 0x0011e5c0 VTunerMainPage::ChangeTunerBand
void VTunerMainPage::ChangeTunerBand(int mode) {
    StopTunerSeekScan();
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "ChangeTunerBand", 0x895);
        return;
    }
    const bool fm = m_pImpl_->m_station[kAmfmStatusBand] < 3;
    int channel;
    if (fm && mode == 1) {
        channel = 2;
    } else if (!fm && mode == 0) {
        channel = 1;
    } else {
        return;
    }
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->OnGetSeekmodeOpera();
    amfm->OnStationListTypeOpera(mode);
    VAudioProxy::Instance()->SetTargetPrimaryAudioChannel(channel);
    VAudioProxy::Instance()->InsertAudioMode((uint8_t)channel);
}

// 0x0011e6b4 VTunerMainPage::ChangeTunerBand
void VTunerMainPage::ChangeTunerBand() {
    if (IsPushUpShow()) return;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "ChangeTunerBand", 0x8ab);
        return;
    }
    ChangeTunerBand(m_pImpl_->m_station[kAmfmStatusBand] < 3 ? 1 : 0);
}

// 0x0012168c VTunerMainPage::SetTunerBandChangingFlag
void VTunerMainPage::SetTunerBandChangingFlag(uint8_t on) {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "SetTunerBandChangingFlag", 0xb35);
        return;
    }
    TunerBandFlagSet(on);
}

void VTunerMainPage::SetTunerBandChangingFlagFromVmf(uint8_t on) {
    TunerBandFlagSetFromVmf(on);
}

// 0x00121604 VTunerMainPage::IsTunerBandChanging
uint8_t VTunerMainPage::IsTunerBandChanging() const {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "IsTunerBandChanging", 0xb2b);
        return 0;
    }
    return TunerBandFlagGet();
}

// 0x001215f8 VTunerMainPage::IsUpdating
// Name is ours.
bool VTunerMainPage::IsUpdating() const {
    return m_pImpl_->m_updating != 0;
}

// The first detent shows the tune bar (stopping a seek / scan); while it is
// shown, detents add up and are sent 30 ms after the last one
// (OnTuneFastTimeOut). A detent that stops a seek / scan is not counted.
// Name is ours (the body of RREUpHandler / RREDnHandler).
void VTunerMainPage::TuneStep(int delta, const char* func, int line) {
    if (IsPushUpShow()) return;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", func, line);
        return;
    }
    if (!KnobPermitted(this)) return;
    g_tunerKnobUsed = 1;
    if (!IsTuneBarShow()) {
        ShowManualTuneBar(true);
        StopTunerSeekScan();
        return;
    }
    if (StopTunerSeekScan()) return;
    m_pImpl_->m_step_count += delta;
    m_pImpl_->m_fast_timer.start();
}

// 0x0011e84c VTunerMainPage::RREUpHandler
void VTunerMainPage::RREUpHandler() {
    TuneStep(1, "RREUpHandler", 0x8ce);
}

// 0x0011e974 VTunerMainPage::RREDnHandler
void VTunerMainPage::RREDnHandler() {
    TuneStep(-1, "RREDnHandler", 0x8e9);
}

// A knob push release stops a seek (tuner states 2..5) or scan, or starts a
// scan when the tune bar is hidden; the tune bar is then hidden.
// 0x0011ea9c VTunerMainPage::RREPushHandler
void VTunerMainPage::RREPushHandler(int state) {
    if (IsPushUpShow()) return;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "RREPushHandler", 0x903);
        return;
    }
    if (!KnobPermitted(this)) return;
    if (!IsReleaseState(state)) return;
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t s = amfm->GetTunerState();
    if (s >= 2 && s <= 5) {
        amfm->OnSeekStopOpera();
    } else if (IsTunerScanning()) {
        amfm->OnScanStopOpera();
    } else if (!IsTuneBarShow()) {
        amfm->OnScanOpera();
    }
    if (IsTuneBarShow()) ShowManualTuneBar(false);
}

// The presets bar takes no touch while the push-up is shown.
// 0x001214d0 VTunerMainPage::OnPushUpCtrlVisibilityChanged
void VTunerMainPage::OnPushUpCtrlVisibilityChanged(Item* item) {
    VlpushupCtrl* push = item ? dynamic_cast<VlpushupCtrl*>(item) : 0;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnPushUpCtrlVisibilityChanged", 0xb0a);
        return;
    }
    if (!m_pImpl_->m_pPresets) {
        LogNull("m_pImpl_->m_pPresets", "OnPushUpCtrlVisibilityChanged", 0xb0b);
        return;
    }
    if (!push || push != m_pImpl_->m_pPushUp) return;
    m_pImpl_->m_pPresets->setTouchDisable(push->IsVisible());
}

// Every 32 ms (fresh timer) and after a copy: redraws while the station
// copy is new.
// 0x0011f43c VTunerMainPage::OnUpdating
void VTunerMainPage::OnUpdating() {
    VTunerMainPageImpl_* impl = m_pImpl_;
    if (!impl) {
        LogNull("m_pImpl_", "OnUpdating", 0x94c);
        return;
    }
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    amfm->SetCurrBand(impl->m_station[kAmfmStatusBand] > 2 ? 1 : 0);
    // UpdateAllDatas: an auto-store state resets the next button.
    if ((uint8_t)(amfm->GetTunerState() - 12) < 2) {
        if (!impl->m_pNext) {
            LogNull("m_pNext", "UpdateAllDatas", 0x4b6);
        } else if (impl->m_pNext->GetSelectIndex() != 0) {
            impl->ShowScan(false);
        }
    }
    if (!IsActive() && impl->m_has_station && !VPageManager::Instance()->IsScreenInStack(kScreen)) return;
    if (!impl->m_station_dirty) return;
    uint8_t st[kAmfmStatusLen];
    VTunerData::Instance()->GetStationInfo(st);
    if ((uint8_t)(st[kAmfmStatusState] - 12) < 2 && impl->m_has_station && impl->m_resumed) return;
    if (impl->IsDrawingLocked()) return;
    impl->m_flagf2 = 1;
    impl->UpdatePresetsInfo();
    impl->UpdateBankChanging();
    bool scanning = IsTunerScanning();
    if (scanning && VPageManager::Instance()->HasScreenEntry(kScrTunerScan)) scanning = false;
    impl->ShowScan(scanning);
    impl->UpdateStationInfo();
    impl->UpdateFreqInfo();
    impl->m_flagf2 = 0;
    impl->m_station_dirty = 0;
    impl->m_presets_dirty = 0;
}

// A status record (0x3d) that matches the audio source updates the copy
// (and VTunerData); one on the other band side only redraws the station
// text while seeking / scanning. Part of 0x00121ad8; name is ours.
void VTunerMainPage::ReceiveAmfmStatus(const uint8_t* st) {
    VTunerMainPageImpl_* impl = m_pImpl_;
    if (!impl) {
        LogNull("m_pImpl_", "ReceiveMsg", 0x771);
    } else {
        if (impl->m_flag14d && IsTunerSeeking()) return;
        impl->m_flag14d = 0;
    }
    const bool fm = st[kAmfmStatusBand] < 3;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "ReceiveMsg", 0x795);
    } else if (VPowerProxy::Instance()->GetPlatformType() == kPlatformLowline &&
               VPowerProxy::Instance()->GetCodingFlag88() == 1) {
        m_pImpl_->m_flag151 = fm ? 1 : 0;
        if (!fm) return;
    } else {
        m_pImpl_->m_flag151 = 1;
    }
    const int mode = VAudioProxy::Instance()->GetAudioMode();
    const bool mismatch = (mode == kAudioModeFm && !fm) || (mode == kAudioModeAm && fm);
    if (mismatch) {
        const uint8_t state = st[kAmfmStatusState];
        if (state != 2 && state != 3 && state != 6 && state != 7 && state != 8) return;
        if (!m_pImpl_) {
            LogNull("m_pImpl_", "ReceiveMsg", mode == kAudioModeFm ? 0x7a7 : 0x7c0);
            return;
        }
        memcpy(m_pImpl_->m_station, st, 10);
        m_pImpl_->UpdateStationInfo();
        return;
    }
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "ReceiveMsg", 2000);
    } else if (fm != (m_pImpl_->m_station[kAmfmStatusBand] < 3)) {
        SetTunerBandChangingFlag(1);
    }
    VTunerData::Instance()->SetStationInfo(st);
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "ReceiveMsg", 0x81a);
    } else {
        m_pImpl_->CopyStationInfo();
    }
    if (m_flag6c) {
        if (!m_pImpl_) {
            LogNull("m_pImpl_", "ReceiveMsg", 0x81f);
        } else {
            m_pImpl_->UpdateStationInfo();
        }
    }
    if (!IsTunerBandChanging()) return;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "ReceiveMsg", 0x825);
    } else {
        VTunerData::Instance()->GetPresets(m_pImpl_->m_presets);
        m_pImpl_->m_presets_dirty = 1;
    }
    SetTunerBandChangingFlag(0);
}

// DISPLAY_MSG handler: tuner status, band change and presets (group 0x6f).
// The type 6 / 0x0e messages stock also handles (tune bar knob flag, a
// presets refresh) have no producer in ours yet.
// TODO(phase3e): their producers: type 0x0e grp 1 is the language refresh
// (see VBasePage::OnReceiveMsg); the type 6 producer is not identified yet
// and is tracked with it.
// Stock logs it as ReceiveMsg.
// 0x00121ad8 VTunerMainPage::OnReceiveMsg
void VTunerMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 0x0e && msg.grp == 1) {
        if (!m_pImpl_) {
            LogNull("m_pImpl_", "ReceiveMsg", 0x756);
            return;
        }
        m_pImpl_->m_valfc = -1;
        m_pImpl_->UpdatePresetsInfo();
        return;
    }
    VBasePage::OnReceiveMsg(msg);
    if (msg.type != kDisplayMsgVmf) {
        if (msg.type == 6 && msg.grp == 1 && msg.sub == 0 && IsTuneBarShow()) g_tunerKnobUsed = 0;
        return;
    }
    if (msg.grp != kGrpAmfmMsg || msg.sub != 0) return;
    const uint8_t item = msg.data[0];
    const uint8_t* payload = msg.data + 1;
    if (item == kItemBandChanged) {
        SetTunerBandChangingFlag(1);
    } else if (item == kItemStatus) {
        ReceiveAmfmStatus(payload);
    } else if (item == kItemPresets) {
        VTunerData::Instance()->SetPresets(payload);
        if (!m_pImpl_) {
            LogNull("m_pImpl_", "ReceiveMsg", 0x82e);
            return;
        }
        VTunerData::Instance()->GetPresets(m_pImpl_->m_presets);
        m_pImpl_->m_presets_dirty = 1;
        m_pImpl_->UpdatePresetsInfo();
        m_pImpl_->UpdateStationInfo();
    }
}

// Restarts the 10 s tune-bar timeout while the bar is shown after a knob /
// tap and the slider knob is not held. Inlined in many stock slots; name
// is ours.
void VTunerMainPage::RestartShowTimer() {
    if (IsTuneBarShow() && g_tunerKnobUsed && m_pImpl_->m_pTuneIndiBtn->GetState() != 1) {
        m_pImpl_->m_show_timer.start();
    }
}

// A press on tune down / up stops a running seek; any press holds the
// tune-bar timeout.
// 0x00120394 VTunerMainPage::OnTunePress
void VTunerMainPage::OnTunePress(Item* item) {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnTunePress", 0x951);
        return;
    }
    m_pImpl_->m_show_timer.stop();
    if (item != AsItem(m_pImpl_->m_pTuneDown) && item != AsItem(m_pImpl_->m_pTuneUp)) return;
    StopTunerSeek();
}

// Leaving a tune button: after a long press (+0x4c) prev / next seek on and
// tune down / up stop; otherwise the tune-bar timeout restarts.
// STOCK-QUIRK: releasing prev / next after a long press (a manual repeat
// seek, OnTuneLongPress) does not stop there: it starts an automatic seek
// in the same direction (SeekDn / SeekUp). Only tune down / up stop.
// 0x00120460 VTunerMainPage::OnTuneLeave
void VTunerMainPage::OnTuneLeave(Item* item) {
    VTunerMainPageImpl_* impl = m_pImpl_;
    if (!impl) {
        LogNull("m_pImpl_", "OnTuneLeave", 0x95d);
        return;
    }
    if (!impl->m_flag4c) {
        RestartShowTimer();
    } else if (item == AsItem(impl->m_pPrev)) {
        VAMFMProxy::Instance()->OnSeekDnOpera();
    } else if (item == AsItem(impl->m_pNext)) {
        VAMFMProxy::Instance()->OnSeekUpOpera();
    } else {
        VAMFMProxy::Instance()->OnSeekStopOpera();
    }
    m_pImpl_->m_flag4c = 0;
}

// Prev / next seek (or step through stations / presets in seek mode != 0
// with the tune bar hidden); tune down / up step manually. Next while
// scanning stops the scan. A click right after a long press (+0x4c) only
// stops the seek.
// 0x00120590 VTunerMainPage::OnTuneClicked
void VTunerMainPage::OnTuneClicked(Item* item) {
    VTunerMainPageImpl_* impl = m_pImpl_;
    if (!impl) {
        LogNull("m_pImpl_", "OnTuneClicked", 0x978);
        return;
    }
    // Index into stock's member-pointer tables 0x00969aa8 / 0x00969ac8.
    int idx;
    if (item == AsItem(impl->m_pPrev)) {
        idx = 0;
    } else if (item == AsItem(impl->m_pNext)) {
        idx = 1;
    } else if (item == AsItem(impl->m_pTuneDown)) {
        idx = 2;
    } else if (item == AsItem(impl->m_pTuneUp)) {
        idx = 3;
    } else {
        return;
    }
    g_tunerKnobUsed = 1;
    const bool seeking = IsTunerSeeking();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const bool seek_button = idx == 0 || idx == 1;
    bool stop_only = false;
    if (idx == 1) {
        // Inlined IsScanVisible: the next button shows the scan text.
        if (!impl->m_pNext) {
            LogNull("m_pNext", "IsScanVisible", 0x401);
        } else if (impl->m_pNext->GetSelectIndex() != 0) {
            amfm->OnScanStopOpera();
            impl->m_flag4c = 0;
            return;
        }
    }
    if (seek_button) {
        if (!IsTuneBarShow()) {
            if (amfm->GetSeekModeType() != 0) {
                StopTunerSeek();
                if (idx == 0) {
                    amfm->OnStationOrPresetPreviousOpera();
                } else {
                    amfm->OnStationOrPresetNextOpera();
                }
                impl->m_flag4c = 0;
                return;
            }
            amfm->OnSeekStopOpera();
            if (seeking) {
                impl->m_flag4c = 0;
                return;
            }
        } else if (!impl->m_flag4c) {
            stop_only = seeking;
        } else {
            amfm->OnSeekStopOpera();
        }
    } else {
        stop_only = impl->m_flag4c != 0;
    }
    if (stop_only) {
        amfm->OnSeekStopOpera();
    } else {
        switch (idx) {
        case 0: amfm->OnSeekDnOpera(); break;
        case 1: amfm->OnSeekUpOpera(); break;
        case 2: amfm->OnManualSeekDnOpera(); break;
        default: amfm->OnManualSeekUpOpera(); break;
        }
    }
    m_pImpl_->m_flag4c = 0;
}

// Holding tune up / next repeat-seeks up, any other tune button down, once
// a running seek is stopped or with the tune bar shown.
// 0x00120854 VTunerMainPage::OnTuneLongPress
void VTunerMainPage::OnTuneLongPress(Item* item) {
    VTunerMainPageImpl_* impl = m_pImpl_;
    if (!impl) {
        LogNull("m_pImpl_", "OnTuneLongPress", 0x9b8);
        return;
    }
    const bool up = item == AsItem(impl->m_pTuneUp) || item == AsItem(impl->m_pNext);
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    if (!IsTunerSeeking() && !IsTuneBarShow()) return;
    amfm->OnSeekStopOpera();
    if (up) {
        amfm->OnManualRepeatSeekUpOpera();
    } else {
        amfm->OnManualRepeatSeekDnOpera();
    }
    m_pImpl_->m_flag4c = 1;
}

// Slider moved: the slider position becomes the setting frequency, sent
// unless +0xf2 is set.
// 0x0012096c VTunerMainPage::OnTuneValueChanged
void VTunerMainPage::OnTuneValueChanged(int32_t iVal) {
    VTunerMainPageImpl_* impl = m_pImpl_;
    if (!impl) {
        LogNull("m_pImpl_", "OnTuneValueChanged", 0x9c4);
        return;
    }
    RestartShowTimer();
    // Inlined RefreshTuneSliderInfo.
    if (!impl->m_pTuneIndi) {
        LogNull("m_pTuneIndi", "RefreshTuneSliderInfo", 0x49c);
        return;
    }
    const uint16_t freq = impl->SliderPosToFreqForBand(iVal);
    VAMFMProxy::Instance()->SetSettingFreq(freq);
    if (!impl->m_flagf2) VAMFMProxy::Instance()->OnSetFrequencyOpera();
}

// 0x00120b20 VTunerMainPage::OnTuneBtnPress
void VTunerMainPage::OnTuneBtnPress() {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnTuneBtnPress", 0x9ce);
        return;
    }
    m_pImpl_->m_show_timer.stop();
}

// 0x00120bb0 VTunerMainPage::OnTuneBtnRelease
void VTunerMainPage::OnTuneBtnRelease() {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnTuneBtnRelease", 0x9d6);
        return;
    }
    RestartShowTimer();
}

// 0x00120c7c VTunerMainPage::OnTuneFastTimeOut
void VTunerMainPage::OnTuneFastTimeOut() {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnTuneFastTimeOut", 0x9df);
        return;
    }
    VAMFMProxy::Instance()->OnStepOpera(m_pImpl_->m_step_count);
    m_pImpl_->m_step_count = 0;
}

// 0x00120d20 VTunerMainPage::OnTuneShowTimeOut
void VTunerMainPage::OnTuneShowTimeOut() {
    g_tunerKnobUsed = 1;
    ShowManualTuneBar(false);
}

// Stock moc entry 11 is a thunk to OnUpdating (0x0011f43c).
void VTunerMainPage::OnFreshInfoTimeOut() {
    OnUpdating();
}

// 0x00120d3c VTunerMainPage::OnBankSwitcherPress
void VTunerMainPage::OnBankSwitcherPress() {
    ShowManualTuneBar(false);
    StopTunerSeek();
}

// A presets-bar bank switch selects that band (FM1..3 / AM1..3).
// 0x00120d50 VTunerMainPage::OnBankIndexChanged
void VTunerMainPage::OnBankIndexChanged(int32_t index) {
    uint8_t st[kAmfmStatusLen];
    VTunerData::Instance()->GetStationInfo(st);
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnBankIndexChanged", 0xa03);
        return;
    }
    if (index != BankForBand(st[kAmfmStatusBand])) {
        VAMFMProxy::Instance()->OnBandModeOpera((uint8_t)(index + 1));
    }
}

// A preset tap (type 0) on the current bank recalls the preset. Stock
// still recalls when the impl or the presets bar is NULL (it only logs).
// 0x00120e24 VTunerMainPage::OnPresetClicked
void VTunerMainPage::OnPresetClicked(int32_t index, int32_t /*x*/, int32_t /*y*/, int32_t type) {
    if ((index >= 0 ? type : index) != 0) return;
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnPresetClicked", 0xa13);
    } else if (!m_pImpl_->m_pPresets) {
        LogNull("m_pImpl_->m_pPresets", "OnPresetClicked", 0xa14);
    } else {
        if (m_pImpl_->m_pPresets->getShiftingState()) return;
        uint8_t st[kAmfmStatusLen];
        VTunerData::Instance()->GetStationInfo(st);
        if (index / 5 != BankForBand(st[kAmfmStatusBand])) return;
    }
    if (!IsTunerSeeking()) {
        ShowManualTuneBar(false);
    } else {
        StopTunerSeek();
    }
    VAMFMProxy::Instance()->OnPrestCallOpera((char)(index & 0xff));
    StopTunerScan();
}

// Holding a preset stores the current station there (with the key beep).
// Stock reads the impl without a NULL check.
// 0x00120f68 VTunerMainPage::OnPresetLongPress
void VTunerMainPage::OnPresetLongPress(int32_t index) {
    if (index < 0) return;
    VAudioProxy::Instance()->onSetBeepCmd();
    VAMFMProxy::Instance()->OnPrestSetOpera((char)(index & 0xff));
    RestartShowTimer();
    StopTunerScan();
    StopTunerSeek();
    if (index == m_pImpl_->m_pPresets->GetActiveIndex()) {
        m_pImpl_->m_pPresets->SetActivePresetStatus(index, 0);
    }
}

// The band button toggles the FM / AM push-up. Lowline with coding flag
// 0x88 hides its second row.
// 0x00121008 VTunerMainPage::OnControlBarBandClicked
void VTunerMainPage::OnControlBarBandClicked() {
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnControlBarBandClicked", 0xa55);
        return;
    }
    VlpushupCtrl* push = m_pImpl_->m_pPushUp;
    if (!push) {
        LogNull("m_pImpl_->m_pPushUp", "OnControlBarBandClicked", 0xa56);
        return;
    }
    push->SetPushUpVisible(!push->IsPushUpVisible());
    VPowerProxy* power = VPowerProxy::Instance();
    const bool fm_locked = power->GetPlatformType() == kPlatformLowline && power->GetCodingFlag88() == 1;
    push->SetItemShown(1, !fm_locked);
    VAMFMProxy::Instance()->SetFlag3d(push->IsPushUpVisible() ? 1 : 0);
}

// Stops a scan or seek, asks for the station list of the band side and
// opens the station list (0xfb).
// 0x00121164 VTunerMainPage::OnControlBarStationListClicked
void VTunerMainPage::OnControlBarStationListClicked() {
    m_flag6c = 1;
    HidePushUp();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t s = amfm->GetTunerState();
    if (s == 8 || s == 6 || s == 7) amfm->OnScanStopOpera();
    if (amfm->GetTunerState() == 2 || amfm->GetTunerState() == 3) amfm->OnSeekStopOpera();
    // STOCK-QUIRK: stock reads the impl here without a NULL check.
    amfm->SetCurrBand(m_pImpl_->m_station[kAmfmStatusBand] > 2 ? 1 : 0);
    amfm->OnGetStaionListInfoOpera();
    VDisplayProxy::Instance()->PushPage(kScrStationList);
}

// 0x00121210 VTunerMainPage::OnControlBarManuClicked
void VTunerMainPage::OnControlBarManuClicked() {
    HidePushUp();
    ShowManualTuneBar(true);
    StopTunerScan();
}

// 0x00121230 VTunerMainPage::OnControlBarSetupClicked
void VTunerMainPage::OnControlBarSetupClicked() {
    HidePushUp();
    VDisplayProxy::Instance()->PushPage(kScrTunerSetup);
}

// 0x001217cc VTunerMainPage::OnPushUpFMClicked
void VTunerMainPage::OnPushUpFMClicked() {
    HidePushUp();
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnPushUpFMClicked", 0xa99);
        return;
    }
    if (m_pImpl_->m_station[kAmfmStatusBand] > 2) {
        ChangeTunerBand(0);
        SetTunerBandChangingFlag(1);
    }
}

// 0x00121714 VTunerMainPage::OnPushUpAMClicked
void VTunerMainPage::OnPushUpAMClicked() {
    HidePushUp();
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnPushUpAMClicked", 0xaac);
        return;
    }
    if (m_pImpl_->m_station[kAmfmStatusBand] < 3) {
        ChangeTunerBand(1);
        SetTunerBandChangingFlag(1);
    }
}

// Sliding starts: a running seek stops (+0x14d remembers it).
// 0x00121248 VTunerMainPage::OnTuneSlidingIndiClicked
void VTunerMainPage::OnTuneSlidingIndiClicked() {
    if (!IsTunerSeeking()) return;
    VAMFMProxy::Instance()->OnSeekStopOpera();
    if (!m_pImpl_) {
        LogNull("m_pImpl_", "OnTuneSlidingIndiClicked", 0xac0);
        return;
    }
    m_pImpl_->m_flag14d = 1;
}

// Sliding ends: the knob snaps to the slider position of the frequency
// under iValue (nothing is sent; OnTuneValueChanged already did). While
// a seek stopped by OnTuneSlidingIndiClicked is still running, it waits.
// 0x001212e8 VTunerMainPage::OnTuneSlidingEnd
void VTunerMainPage::OnTuneSlidingEnd(Item* /*item*/, int32_t iValue) {
    VTunerMainPageImpl_* impl = m_pImpl_;
    if (!impl) {
        LogNull("m_pImpl_", "OnTuneSlidingEnd", 0xacd);
        return;
    }
    if (!impl->m_pTuneIndi) {
        LogNull("m_pImpl_->m_pTuneIndi", "OnTuneSlidingEnd", 0xace);
        return;
    }
    if (impl->m_flag14d && IsTunerSeeking()) return;
    impl->m_flag14d = 0;
    int32_t x = 0, y = 0, w = 0, h = 0;
    impl->m_pTuneIndi->GetRange(&x, &y, &w, &h);
    int32_t pos = 0;
    if (x <= iValue) pos = (x + w < iValue) ? w : iValue - x;
    const uint16_t freq = impl->SliderPosToFreqForBand(pos);
    const uint8_t* lim = impl->m_band_limits + (impl->m_station[kAmfmStatusBand] < 3 ? 0 : 4);
    const int range = impl->m_pTuneIndi->GetAxisRange(0);
    impl->m_pTuneIndi->SetAxisValue(0, FreqToSliderPos(Le16(lim), Le16(lim + 2), freq, range));
}

// Keys on screen 0xf9: the knob (7 / 8 / push 6) is the page's and is taken
// (release_key returns 1); the page keys (2, 4, 5, 10; 3 on the lowline
// platform) cancel a scan or seek on release and go on to the filters;
// RADIO (1) on release switches FM <-> AM (or only hides the tune bar) and
// also goes on to the filters.
// 0x00121884 VTunerMainPage::IgdtKeyHandler
unsigned VTunerMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VTunerMainPage* page = dynamic_cast<VTunerMainPage*>(VPageManager::Instance()->FindPage(kScreen));
    if (key != kKeyRadio) {
        bool cancel_key = key == 2 || key == 4 || key == 5 || key == kKeyApp;
        if (key == kKeyVoice) {
            if (VPowerProxy::Instance()->GetPlatformType() != kPlatformLowline) return 0;
            cancel_key = true;
        }
        if (cancel_key && IsReleaseState(state)) {
            if (IsTunerScanning()) {
                VAMFMProxy::Instance()->OnScanCancleOpera();
            } else if (IsTunerSeeking()) {
                VAMFMProxy::Instance()->OnSeekCancelOpera();
            }
        }
        if (key == kKeyTuneUp) {
            if (page) page->RREUpHandler();
            return hmi_wrapper_igdt_release_key(kKeyTuneUp) ? 1 : 0;
        }
        if (key == kKeyTuneDown) {
            if (page) page->RREDnHandler();
            return hmi_wrapper_igdt_release_key(kKeyTuneDown) ? 1 : 0;
        }
        if (key != kKeyTunePush) return 0;
        if (page) page->RREPushHandler(state);
        return hmi_wrapper_igdt_release_key(kKeyTunePush) ? 1 : 0;
    }
    if (state != 4 && state != 6 && state != 8) return 0;
    if (!page) return 0;
    if (!page->IsActive() && !VPageManager::Instance()->IsScreenInStack(kScreen)) return 0;
    VPowerProxy* power = VPowerProxy::Instance();
    if (power->IsHMIOn() == 0 && power->GetTempProtect() == 0) return 0;
    const int mode = VAudioProxy::Instance()->GetAudioMode();
    if (mode == kAudioModeNoBandKey1 || mode == kAudioModeNoBandKey2) return 0;
    if (page->IsTuneBarShow()) {
        StopTunerSeek();
        page->ShowManualTuneBar(false);
        return 0;
    }
    if (!(power->GetPlatformType() == kPlatformLowline && power->GetCodingFlag88() == 1)) {
        page->ChangeTunerBand();
        page->SetTunerBandChangingFlag(1);
    }
    page->HidePushUp();
    return 0;
}
