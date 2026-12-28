// Stock source: display/page/climate/vClimate_parkheater.cpp
#include "display/page/climate/vClimate_parkheater.h"

#include <stdio.h>
#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_strings.h"
#include "display/page/base/pagemanager.h"
#include "display/page/climate/vClimate_seatheater_popup.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrParkheater = 0x21;

const uint32_t kAccentTags[30] = {
    0x42101a59, 0x42101a5a, 0x42101a5b,
    0x42101a8c, 0x42101a8d, 0x42101a8e, 0x42101a8f, 0x42101a90, 0x42101a91,
    0x42101a92, 0x42101a93, 0x42101a94,
    0x42101aac, 0x42101aad, 0x42101aae, 0x42101aaf, 0x42101ab0, 0x42101ab1,
    0x42101ab2, 0x42101ab3, 0x42101ab4,
    0x42101ab5, 0x42101ab6, 0x42101ab7, 0x42101ab8, 0x42101ab9, 0x42101aba,
    0x42101abb, 0x42101abc, 0x42101abd,
};

uint32_t ParkheaterAccent() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

uint32_t WeekdayStringId(uint8_t weekday) {
    switch (weekday) {
    case 1: return 0xbcb2u;
    case 2: return 0xbce7u;
    case 3: return 0xbd1fu;
    case 4: return 0xbd55u;
    case 5: return 0xbd8au;
    case 6: return 0xbdbau;
    case 7: return 0xbdebu;
    case 8: return 0xbc80u;
    default: return 0xbcb2u;
    }
}

void FormatClockTime(uint8_t hour, uint8_t minute, bool fmt24, char* out, size_t out_sz) {
    if (fmt24) {
        snprintf(out, out_sz, "%u:%02u", static_cast<unsigned>(hour), static_cast<unsigned>(minute));
    } else {
        const unsigned h12 = (hour % 12 == 0) ? 12u : static_cast<unsigned>(hour % 12);
        const char* ampm = hour < 12 ? "AM" : "PM";
        snprintf(out, out_sz, "%u:%02u %s", h12, static_cast<unsigned>(minute), ampm);
    }
}

void GetStringUtf8(uint32_t str_id, char* out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    const char* s = IgdtGetString(str_id, VDisplayProxy::Instance()->GetLanguage());
    snprintf(out, out_sz, "%s", s ? s : "");
}

void StyleButtonText(IgdtButton* btn) {
    if (!btn) return;
    if (IgdtTextItem* t0 = btn->GetTextItem(0)) {
        t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x002b02ac VClimateParkheaterPage::VClimateParkheaterPage
VClimateParkheaterPage::VClimateParkheaterPage()
    : m_carModel(1),
      m_carBase(0), m_carHeat(0), m_carVent(0),
      m_btnBack(0), m_btnOff(0), m_btnStatus(0), m_btnTimer(0), m_btnAdjust(0),
      m_statusHeat(0), m_statusVent(0),
      m_time1(0), m_time2(0), m_time3(0), m_timeOff(0),
      m_statusList(0), m_timeList(0), m_mainList(0),
      m_statusDropdown(0), m_timeDropdown(0),
      m_modeText(0), m_departText1(0), m_departText2(0), m_departText3(0),
      m_warnText1(0), m_warnText2(0), m_warnText3(0),
      m_errorTimer(0), m_idleTimer(0), m_warnActive(false) {
    connect(&m_errorTimer, SIGNAL(timeout()), this, SLOT(OnErrorTextTimeout()));
    connect(&m_idleTimer, SIGNAL(timeout()), this, SLOT(OnParkheaterTimeout()));

    m_carModel = VPowerProxy::Instance()->GetVehicleModel();
    if (VAppConnectProxy::Instance()->GetRegionMode() == 0 && m_carModel > 10) {
        m_carModel = 17;
    }

    m_carBase = ControlCreator::CreateDynamicItem(this, kScrParkheater, 0x430001b1);
    m_carHeat = ControlCreator::CreateDynamicItem(this, kScrParkheater, 0x430001b2);
    if (m_carHeat) m_carHeat->SetVisibility(false);
    m_carVent = ControlCreator::CreateDynamicItem(this, kScrParkheater, 0x430001b3);
    if (m_carVent) m_carVent->SetVisibility(false);

    m_btnBack = ControlCreator::CreateButton(kScrParkheater, 0x40100c50, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btnBack) {
        connect(m_btnBack, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
        AddChild(m_btnBack);
    }

    const uint32_t accent = ParkheaterAccent();
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c64, 0x18e, 0x3b, 3, 0x1a6, 2);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c56, 0, 0x3d, 800, 0xc, 1);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c68, 0x1a6, 0x82, 0x163, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c6c, 0x1a6, 0xc6, 0x163, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c70, 0x1a6, 0x10a, 0x163, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c78, 0x1ad, 0x82, 0x155, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c84, 0x1ad, 0xc6, 0x155, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c88, 0x1ad, 0x10a, 0x155, 3, 1);
    ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c8c, 0x1ad, 0x14e, 0x155, 3, 1);

    m_modeText = ControlCreator::CreateText(kScrParkheater, 0x451002c4);
    if (m_modeText) AddChild(m_modeText);

    m_btnOff = ControlCreator::CreateButton(this, kScrParkheater, 0x40100c57, 0x107, 0x4b, 0x81, 0x3c, 3);
    if (m_btnOff) {
        StyleButtonText(m_btnOff);
        connect(m_btnOff, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnModeClicked()));
        m_btnOff->SetVisibility(false);
    }

    m_btnStatus = ControlCreator::CreateButton(this, kScrParkheater, 0x40100c66, 0x1a6, 0x3f, 0x163, 0x47, 0);
    if (m_btnStatus) {
        StyleButtonText(m_btnStatus);
        connect(m_btnStatus, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnStatusClicked()));
    }
    m_btnTimer = ControlCreator::CreateButton(this, kScrParkheater, 0x40100c69, 0x1a6, 0x83, 0x163, 0x47, 0);
    if (m_btnTimer) {
        StyleButtonText(m_btnTimer);
        connect(m_btnTimer, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnTimerClicked()));
    }
    m_btnAdjust = ControlCreator::CreateButton(this, kScrParkheater, 0x40100c6d, 0x1a6, 0xc7, 0x163, 0x47, 0);
    if (m_btnAdjust) {
        StyleButtonText(m_btnAdjust);
        connect(m_btnAdjust, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnAdjustClicked()));
    }

    m_statusHeat = ControlCreator::CreateSelectButton(kScrParkheater, 0x40100c75, 0x1a6, 0x3f, 0x163, 0x47, 0);
    if (m_statusHeat) {
        StyleButtonText(m_statusHeat);
        connect(m_statusHeat, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnHeatClicked()));
        AddChild(m_statusHeat);
    }
    m_statusVent = ControlCreator::CreateSelectButton(kScrParkheater, 0x40100c79, 0x1a6, 0x83, 0x163, 0x47, 0);
    if (m_statusVent) {
        StyleButtonText(m_statusVent);
        connect(m_statusVent, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnVentilationClicked()));
        AddChild(m_statusVent);
    }

    m_time1 = ControlCreator::CreateSelectButton(kScrParkheater, 0x40100c81, 0x1a6, 0x83, 0x163, 0x47, 0);
    if (m_time1) {
        StyleButtonText(m_time1);
        if (IgdtTextItem* t1 = m_time1->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(m_time1, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnTime1Clicked()));
        AddChild(m_time1);
    }
    m_time2 = ControlCreator::CreateSelectButton(kScrParkheater, 0x40100c85, 0x1a6, 0xc7, 0x163, 0x47, 0);
    if (m_time2) {
        StyleButtonText(m_time2);
        if (IgdtTextItem* t1 = m_time2->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(m_time2, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnTime2Clicked()));
        AddChild(m_time2);
    }
    m_time3 = ControlCreator::CreateSelectButton(kScrParkheater, 0x40100c89, 0x1a6, 0x10b, 0x163, 0x47, 0);
    if (m_time3) {
        StyleButtonText(m_time3);
        if (IgdtTextItem* t1 = m_time3->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(m_time3, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnTime3Clicked()));
        AddChild(m_time3);
    }
    m_timeOff = ControlCreator::CreateSelectButton(kScrParkheater, 0x40100c8d, 0x1a6, 0x14f, 0x163, 0x47, 0);
    if (m_timeOff) {
        StyleButtonText(m_timeOff);
        connect(m_timeOff, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnTimeoffClicked()));
        AddChild(m_timeOff);
    }

    CompositeBackground* statusBg = ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c74, 0x198, 0x31, 0x17f, 0xa7, 3);
    CompositeBackground* timeBg = ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c80, 0x198, 0x75, 0x17f, 0x12f, 3);
    CompositeBackground* statusCursor = ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c7c, 0x1a6, 0x83, 0x163, 0x47, 3);
    CompositeBackground* timeCursor = ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c90, 0x1a6, 0x83, 0x163, 0x47, 3);
    CompositeBackground* listCursor = ControlCreator::CreateCompositeBackground(this, kScrParkheater, 0x40100c91, 0x1a6, 0x83, 0x163, 0x47, 3);

    ItemContainer statusItems;
    if (m_statusHeat) { m_statusHeat->SetCursor(statusCursor); statusItems.push_back(m_statusHeat); }
    if (m_statusVent) { m_statusVent->SetCursor(statusCursor); statusItems.push_back(m_statusVent); }
    m_statusList = new StaticList(0x1a6, 0x3f, 0x163, 0x19b, statusItems, 0, 0x40100c73, 0, 0x44, -3);
    m_statusDropdown = new VDropdownCtrl(2, m_statusList, 0x100045d, 0x40100c72, statusBg, 0);
    m_statusDropdown->ShowDropDown(false, 0, false);
    AddChild(m_statusDropdown);

    ItemContainer timeItems;
    if (m_time1) { m_time1->SetCursor(timeCursor); timeItems.push_back(m_time1); }
    if (m_time2) { m_time2->SetCursor(timeCursor); timeItems.push_back(m_time2); }
    if (m_time3) { m_time3->SetCursor(timeCursor); timeItems.push_back(m_time3); }
    if (m_timeOff) { m_timeOff->SetCursor(timeCursor); timeItems.push_back(m_timeOff); }
    m_timeList = new StaticList(0x1a6, 0x83, 0x163, 0x19b, timeItems, 0, 0x40100c7f, 0, 0x44, -3);
    m_timeDropdown = new VDropdownCtrl(4, m_timeList, 0x1000462, 0x40100c7e, timeBg, 0);
    m_timeDropdown->ShowDropDown(false, 0, false);
    AddChild(m_timeDropdown);

    ItemContainer mainItems;
    if (m_btnStatus) { m_btnStatus->SetCursor(listCursor); mainItems.push_back(m_btnStatus); }
    if (m_btnTimer) { m_btnTimer->SetCursor(listCursor); mainItems.push_back(m_btnTimer); }
    if (m_btnAdjust) { m_btnAdjust->SetCursor(listCursor); mainItems.push_back(m_btnAdjust); }
    m_mainList = new StaticList(0x1a6, 0x3f, 0x163, 0xcc, mainItems, 0, 0x40100c65, 0, 0x44, -3);
    AddChild(m_mainList);

    // Stock 0x002b02ac:830-873 adds all 7 text items as children, hides them,
    // and calls SetX(0x30) (48). STOCK-QUIRK: dyn_txt records start at x=24
    // (so m_orig_x=24); SetX(48) makes VMoveableBase::SetX compute 48-24 = 24
    // when SetVisibility(true) later restores the text onto the screen.
    m_departText1 = ControlCreator::CreateText(kScrParkheater, 0x451002c9);
    m_departText2 = ControlCreator::CreateText(kScrParkheater, 0x451002ca);
    m_departText3 = ControlCreator::CreateText(kScrParkheater, 0x451002cb);
    m_warnText1 = ControlCreator::CreateText(kScrParkheater, 0x451002c6);
    m_warnText2 = ControlCreator::CreateText(kScrParkheater, 0x451002c7);
    m_warnText3 = ControlCreator::CreateText(kScrParkheater, 0x451002c8);
    IgdtTextItem* texts[6] = {m_departText1, m_departText2, m_departText3, m_warnText1, m_warnText2, m_warnText3};
    for (int i = 0; i < 6; ++i) {
        if (texts[i]) AddChild(texts[i]);
    }
    IgdtTextItem* allTexts[7] = {m_modeText, m_departText1, m_departText2, m_departText3,
                                 m_warnText1, m_warnText2, m_warnText3};
    for (int i = 0; i < 7; ++i) {
        if (allTexts[i]) allTexts[i]->SetVisibility(false);
    }
    for (int i = 0; i < 7; ++i) {
        if (allTexts[i]) allTexts[i]->SetX(0x30);
    }
}

VClimateParkheaterPage::~VClimateParkheaterPage() {}

// 0x002a7bf0 VClimateParkheaterPage::IsBlocked
bool VClimateParkheaterPage::IsBlocked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (VPowerProxy::Instance()->GetIgnitionStatus() == 0 && !diag->AdaptationBit(9, 1)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(3);
        return true;
    }
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(9, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return true;
    }
    if (car.speedDrivingLock && !diag->AdaptationBit(9, 2)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return true;
    }
    return false;
}

// 0x002a8be4 VClimateParkheaterPage::UpdateVehicleSprites
void VClimateParkheaterPage::UpdateVehicleSprites() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const int idx = m_carModel > 0 ? m_carModel - 1 : 0;
    if (m_carBase) m_carBase->SetDynIndex(idx);
    if (car.climParkActive == 0) {
        if (m_carHeat) m_carHeat->SetVisibility(false);
        if (m_carVent) m_carVent->SetVisibility(false);
    } else if (car.climParkMode == 1) {
        if (m_carHeat) {
            m_carHeat->SetVisibility(true);
            m_carHeat->SetDynIndex(idx);
        }
        if (m_carVent) m_carVent->SetVisibility(false);
    } else if (car.climParkMode == 2) {
        if (m_carVent) {
            m_carVent->SetVisibility(true);
            m_carVent->SetDynIndex(idx);
        }
        if (m_carHeat) m_carHeat->SetVisibility(false);
    }
}

// 0x002a9374 VClimateParkheaterPage::UpdateWarningText
void VClimateParkheaterPage::UpdateWarningText() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool err0 = car.climParkStatus[0] == 1;
    const bool errFuel = car.climParkStatus[1] == 1;
    const bool errBatt = car.climParkStatus[2] == 1;
    const bool errDefect = car.climParkStatus[3] == 1;
    const bool anyErr = err0 || errFuel || errBatt || errDefect;
    m_warnActive = anyErr;
    if (!anyErr) {
        if (m_warnText1) m_warnText1->SetVisibility(false);
        if (m_warnText2) m_warnText2->SetVisibility(false);
        if (m_warnText3) m_warnText3->SetVisibility(false);
        return;
    }
    if (m_departText1) m_departText1->SetVisibility(false);
    if (m_departText2) m_departText2->SetVisibility(false);
    if (m_departText3) m_departText3->SetVisibility(false);
    if (m_btnOff) m_btnOff->SetVisibility(false);
    if (m_modeText) m_modeText->SetVisibility(false);

    if (errFuel && errBatt) {
        if (m_warnText1) { m_warnText1->SetText(0xb9a3u); m_warnText1->SetVisibility(true); }
        if (m_warnText2) { m_warnText2->SetText(0xb9fdu); m_warnText2->SetVisibility(true); }
        if (m_warnText3) m_warnText3->SetVisibility(false);
    } else if (errFuel) {
        if (m_warnText1) { m_warnText1->SetText(0xb836u); m_warnText1->SetVisibility(true); }
        if (m_warnText2) { m_warnText2->SetText(0xb88cu); m_warnText2->SetVisibility(true); }
        if (m_warnText3) m_warnText3->SetVisibility(false);
    } else if (errBatt) {
        if (m_warnText1) { m_warnText1->SetText(0xb929u); m_warnText1->SetVisibility(true); }
        if (m_warnText2) { m_warnText2->SetText(0xb97cu); m_warnText2->SetVisibility(true); }
        if (m_warnText3) m_warnText3->SetVisibility(false);
    } else {
        if (m_warnText1) { m_warnText1->SetText(0xba66u); m_warnText1->SetVisibility(true); }
        if (m_warnText2) m_warnText2->SetVisibility(false);
        if (m_warnText3) m_warnText3->SetVisibility(false);
    }
    m_errorTimer.setInterval(5000);
    m_errorTimer.start();
}

// 0x002ac354 VClimateParkheaterPage::UpdateModeAndDepartureText
void VClimateParkheaterPage::UpdateModeAndDepartureText() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_warnActive) return;

    if (car.climParkActive != 0) {
        if (m_departText1) m_departText1->SetVisibility(false);
        if (m_departText2) m_departText2->SetVisibility(false);
        if (m_departText3) m_departText3->SetVisibility(false);
        if (car.climParkMode == 1 || car.climParkMode == 2) {
            if (m_modeText) {
                m_modeText->SetText(car.climParkMode == 1 ? 0xbf1du : 0xbf46u);
                m_modeText->SetVisibility(true);
            }
            if (m_btnOff) {
                m_btnOff->SetText(0, 0xbfabu);
                m_btnOff->SetVisibility(true);
            }
        } else {
            if (m_modeText) m_modeText->SetVisibility(false);
            if (m_btnOff) m_btnOff->SetVisibility(false);
        }
        return;
    }

    if (m_modeText) m_modeText->SetVisibility(false);
    if (m_btnOff) m_btnOff->SetVisibility(false);

    const uint8_t sel = car.climParkTimerSel;
    if (sel == 0 || sel > 3) {
        if (m_departText1) { m_departText1->SetText(0xc040u); m_departText1->SetVisibility(true); }
        if (m_departText2) m_departText2->SetVisibility(false);
        if (m_departText3) { m_departText3->SetText(""); m_departText3->SetVisibility(false); }
        return;
    }

    const CarStatus::ClimTimer& t = car.climTimers[sel - 1];
    const bool fmt24 = !VSystemTimeCalendarProxy::Instance()->GetCalendar().twelve_hour;
    char timeBuf[32];
    FormatClockTime(t.hour, t.minute, fmt24, timeBuf, sizeof(timeBuf));

    if (m_departText1) {
        m_departText1->SetText(0xbe4cu);
        m_departText1->SetVisibility(true);
    }

    char dayBuf[64];
    GetStringUtf8(WeekdayStringId(t.weekday), dayBuf, sizeof(dayBuf));
    char line2[128];
    snprintf(line2, sizeof(line2), "%s %s", dayBuf, timeBuf);
    if (m_departText2) {
        m_departText2->SetText(line2);
        m_departText2->SetVisibility(true);
    }

    uint8_t dur = car.climParkDuration;
    if (dur < 10) dur = 10;
    else if (dur > 60) dur = 60;
    else if (dur % 10 != 0) dur = static_cast<uint8_t>((dur / 10) * 10);
    char line3[32];
    snprintf(line3, sizeof(line3), "%u min", static_cast<unsigned>(dur));
    if (m_departText3) {
        m_departText3->SetText(line3);
        m_departText3->SetVisibility(true);
    }
}

// 0x002a90dc VClimateParkheaterPage::UpdateStatusRow
void VClimateParkheaterPage::UpdateStatusRow() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_btnStatus) {
        m_btnStatus->SetText(0, car.climParkMode == 1 ? 0xbf9cu : 0xbf7eu);
    }
    if (m_statusHeat) {
        m_statusHeat->SetText(0, 0xbf7eu);
        m_statusHeat->SetSelectIndex(car.climParkMode == 2 ? 1 : 0);
    }
    if (m_statusVent) {
        m_statusVent->SetText(0, 0xbf9cu);
        m_statusVent->SetSelectIndex(car.climParkMode == 1 ? 1 : 0);
    }
    if (m_statusDropdown) {
        m_statusDropdown->SetActive(car.climParkMode == 1 ? 1 : 0);
    }
}

// 0x002aad48 VClimateParkheaterPage::UpdateTimerRow
void VClimateParkheaterPage::UpdateTimerRow() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool fmt24 = !VSystemTimeCalendarProxy::Instance()->GetCalendar().twelve_hour;
    VSelectButtonCtrl* btns[3] = {m_time1, m_time2, m_time3};
    char fullBuf[3][128];
    for (int i = 0; i < 3; ++i) {
        char dayBuf[64];
        char timeBuf[32];
        GetStringUtf8(WeekdayStringId(car.climTimers[i].weekday), dayBuf, sizeof(dayBuf));
        FormatClockTime(car.climTimers[i].hour, car.climTimers[i].minute, fmt24, timeBuf, sizeof(timeBuf));
        snprintf(fullBuf[i], sizeof(fullBuf[i]), "%s %s", dayBuf, timeBuf);
        if (btns[i]) {
            btns[i]->SetText(0, dayBuf);
            btns[i]->SetText(1, timeBuf);
            btns[i]->SetSelectIndex(car.climParkTimerSel == static_cast<uint8_t>(i + 1) ? 1 : 0);
        }
    }
    if (m_timeOff) {
        m_timeOff->SetText(0, 0xbfabu);
        m_timeOff->SetSelectIndex((car.climParkTimerSel == 0 || car.climParkTimerSel > 3) ? 1 : 0);
    }
    if (m_btnTimer) {
        if (car.climParkTimerSel >= 1 && car.climParkTimerSel <= 3) {
            m_btnTimer->SetText(0, fullBuf[car.climParkTimerSel - 1]);
        } else {
            m_btnTimer->SetText(0, 0xbfabu);
        }
    }
    if (m_timeDropdown) {
        const int active = (car.climParkTimerSel >= 1 && car.climParkTimerSel <= 3)
                               ? static_cast<int>(car.climParkTimerSel - 1) : 3;
        m_timeDropdown->SetActive(active);
    }
    if (m_btnAdjust) m_btnAdjust->SetText(0, 0xbfbau);
}

// 0x002ae56c VClimateParkheaterPage::RefreshAll
void VClimateParkheaterPage::RefreshAll() {
    hmi_wrapper_igdt_set_text_id(0x293, 0xbfe1u);
    UpdateVehicleSprites();
    UpdateWarningText();
    UpdateModeAndDepartureText();
    UpdateStatusRow();
    UpdateTimerRow();
}

// 0x002b01b8 VClimateParkheaterPage::Start
void VClimateParkheaterPage::Start() {
    RefreshAll();
    VBasePage::Start();
}

// 0x002a7a44 VClimateParkheaterPage::Stop
void VClimateParkheaterPage::Stop() {
    m_errorTimer.stop();
    m_idleTimer.stop();
    VBasePage::Stop();
}

// 0x002a7b10 VClimateParkheaterPage::OnBtnBackClicked
void VClimateParkheaterPage::OnBtnBackClicked() {
    VPageManager* pm = VPageManager::Instance();
    if (pm->HasScreenEntry(0x5c) || pm->HasScreenEntry(0x26)) return;
    VDisplayProxy::Instance()->RemovePage(kScrParkheater);
}

void VClimateParkheaterPage::OnModeClicked() {
    if (IsBlocked()) return;
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterMode(0);
}

// 0x002abefc VClimateParkheaterPage::OnStatusClicked
void VClimateParkheaterPage::OnStatusClicked() {
    if (IsBlocked()) return;
    if (m_mainList) m_mainList->ClearCursor();
    if (m_statusDropdown) m_statusDropdown->ShowDropDown(true, 0, false);
    UpdateStatusRow();
}

// 0x002abd28 VClimateParkheaterPage::OnTimerClicked
void VClimateParkheaterPage::OnTimerClicked() {
    if (IsBlocked()) return;
    if (m_mainList) m_mainList->ClearCursor();
    if (m_timeDropdown) m_timeDropdown->ShowDropDown(true, 0, false);
    UpdateTimerRow();
}

void VClimateParkheaterPage::OnAdjustClicked() {
    if (IsBlocked()) return;
    VDisplayProxy::Instance()->PushPage(0x23);
}

// 0x002a8378 VClimateParkheaterPage::OnBtnHeatClicked
void VClimateParkheaterPage::OnBtnHeatClicked() {
    if (IsBlocked()) return;
    if (m_statusDropdown) m_statusDropdown->ShowDropDown(false, 0, false);
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterStatus(2);
}

// 0x002a82bc VClimateParkheaterPage::OnBtnVentilationClicked
void VClimateParkheaterPage::OnBtnVentilationClicked() {
    if (IsBlocked()) return;
    if (m_statusDropdown) m_statusDropdown->ShowDropDown(false, 0, false);
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterStatus(1);
}

// 0x002a811c VClimateParkheaterPage::OnBtnTime1Clicked
void VClimateParkheaterPage::OnBtnTime1Clicked() {
    if (IsBlocked()) return;
    if (m_timeDropdown) m_timeDropdown->ShowDropDown(false, 0, false);
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterTimerSelect(1);
}

// 0x002a7f9c VClimateParkheaterPage::OnBtnTime2Clicked
void VClimateParkheaterPage::OnBtnTime2Clicked() {
    if (IsBlocked()) return;
    if (m_timeDropdown) m_timeDropdown->ShowDropDown(false, 0, false);
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterTimerSelect(2);
}

// 0x002a7e1c VClimateParkheaterPage::OnBtnTime3Clicked
void VClimateParkheaterPage::OnBtnTime3Clicked() {
    if (IsBlocked()) return;
    if (m_timeDropdown) m_timeDropdown->ShowDropDown(false, 0, false);
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterTimerSelect(3);
}

// 0x002a7ca0 VClimateParkheaterPage::OnBtnTimeoffClicked
void VClimateParkheaterPage::OnBtnTimeoffClicked() {
    if (IsBlocked()) return;
    if (m_timeDropdown) m_timeDropdown->ShowDropDown(false, 0, false);
    VBAPProxy::Instance()->OnSetBAPClimateParkheaterTimerSelect(0);
}

// 0x002adfd0 VClimateParkheaterPage::OnErrorTextTimeout
void VClimateParkheaterPage::OnErrorTextTimeout() {
    m_errorTimer.stop();
    m_warnActive = false;
    if (m_warnText1) m_warnText1->SetVisibility(false);
    if (m_warnText2) m_warnText2->SetVisibility(false);
    if (m_warnText3) m_warnText3->SetVisibility(false);
    UpdateModeAndDepartureText();
}

// 0x002a845c VClimateParkheaterPage::OnParkheaterTimeout
void VClimateParkheaterPage::OnParkheaterTimeout() {
    if (VPowerProxy::Instance()->GetRemoteWakeFlag() != 0) return;
    const uint32_t mode = VBAPProxy::Instance()->GetCarStatus().climDisplayMode;
    if (mode == 3) {
        VDisplayProxy::Instance()->RemovePage(kScrParkheater);
        VDisplayProxy::Instance()->InsertPage(0x12);
    } else if (mode == 4) {
        VDisplayProxy::Instance()->RemovePage(kScrParkheater);
        VDisplayProxy::Instance()->ForceClosePage(0x8d);
    }
}

// 0x002a8ad0 VClimateParkheaterPage::IgdtTouchScreenHandler
bool VClimateParkheaterPage::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    m_idleTimer.setInterval(10000);
    m_idleTimer.start();
    return VBasePage::IgdtTouchScreenHandler(touch_id, ev);
}

void VClimateParkheaterPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x2f || sel == 0x33 || sel == 0x34 || sel == 0x35 ||
            sel == 0x4e || sel == 0x4f || sel == 0x50 || sel == 0x51 || sel == 0x52) {
            RefreshAll();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

// 0x002abc5c hmi_climate_parkheater_event_handler
unsigned VClimateParkheaterPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    if (key == 7 || key == 8 || key == 6) {
        return hmi_wrapper_igdt_release_key(key) ? 1u : 0u;
    }
    return 0;
}
