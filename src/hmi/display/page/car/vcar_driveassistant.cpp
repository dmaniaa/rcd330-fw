// Stock source: display/page/car/vcar_driveassistant.cpp
#include "display/page/car/vcar_driveassistant.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/page/car/vcar_mfa.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarDriveAssist = 0x09;

void StyleBtn(IgdtButton* btn, ItemBase* cursor, uint32_t text_id) {
    if (!btn) return;
    if (cursor) btn->SetCursor(cursor);
    if (text_id != 0) btn->SetText(0, text_id);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* t = btn->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    if (IgdtTextItem* sub = btn->GetTextItem(1)) sub->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
}

IgdtTextItem* MakeHdr(int y, uint32_t tag, unsigned text_id, uint32_t color_tag, uint32_t str_id) {
    IgdtTextItem* t = new IgdtTextItem(0x16, y, 0x2ad, 0x47, text_id, 0, 0, 0, 0, color_tag, tag, tag);
    t->SetText(str_id);
    return t;
}

} // namespace

// 0x00355eb4 VCarDriveAssistantPage::VCarDriveAssistantPage
VCarDriveAssistantPage::VCarDriveAssistantPage()
    : m_list(0),
      m_scrollbar(0),
      m_title(0),
      m_btn_drive_prog(0),
      m_btn_last_dist(0),
      m_btn_dist(0),
      m_btn_front_active(0),
      m_btn_prewarn(0),
      m_btn_prewarn_sel(0),
      m_btn_low_dist(0),
      m_btn_city(0),
      m_btn_side_active(0),
      m_btn_brightness(0),
      m_btn_blind_active(0),
      m_btn_warn_sound(0),
      m_btn_lane_active(0),
      m_btn_middle_guid(0),
      m_btn_warn_str(0),
      m_btn_vibration(0),
      m_btn_fatigue(0),
      m_btn_precrash(0),
      m_btn_roadsign(0),
      m_btn_ped_active(0),
      m_btn_ped_timing(0),
      m_dd_dist(0),
      m_dd_prog(0),
      m_dd_prewarn(0),
      m_dd_warnstr(0),
      m_dd_ped(0) {
    ControlCreator::CreateCompositeBackground(this, kScrCarDriveAssist, 0x40100404, 0, 0x3f, 800, 0x19b, 3);
    IgdtButton* btn_back = ControlCreator::CreateButton(this, kScrCarDriveAssist, 0x40100406, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (btn_back) connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarDriveAssist, 0x4010040c, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0xb4);
    m_title->SetText(0x2693u);
    AddChild(m_title);

    m_scrollbar = CreateCarMfaScrollbar();
    if (m_scrollbar) AddChild(m_scrollbar);
    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarDriveAssist, 0x40100405, 0x16, 0x3f, 0x2ad, 0x47, 3);
    if (cursor) cursor->SetVisibility(false);

    ItemContainer items;
    // 0..3: ACC
    items.push_back(new ListElem(MakeHdr(0x3f, 0x40100377, 0x90, 0x451000ce, 0x2737u), 10));
    m_btn_drive_prog = ControlCreator::CreateButton(kScrCarDriveAssist, 0x40100378, 0x16, 0x83, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_drive_prog, cursor, 0x241eu);
    if (m_btn_drive_prog) { connect(m_btn_drive_prog, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDriveProgramClicked())); items.push_back(m_btn_drive_prog); }
    m_btn_last_dist = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x40100380, 0x16, 199, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_last_dist, cursor, 0x2362u);
    if (m_btn_last_dist) { connect(m_btn_last_dist, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnLastDistanceClicked())); items.push_back(m_btn_last_dist); }
    m_btn_dist = ControlCreator::CreateButton(kScrCarDriveAssist, 0x40100385, 0x16, 0x10b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_dist, cursor, 0x2657u);
    if (m_btn_dist) { connect(m_btn_dist, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDistanceClicked())); items.push_back(m_btn_dist); }

    // 4..8: Front Assist
    items.push_back(new ListElem(MakeHdr(0x14f, 0x4010038d, 0x96, 0x451000d4, 0x28e1u), 10));
    m_btn_front_active = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x4010038e, 0x16, 0x193, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_front_active, cursor, 0x1ec8u);
    if (m_btn_front_active) { connect(m_btn_front_active, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnFrontSystemActiveClicked())); items.push_back(m_btn_front_active); }
    m_btn_prewarn = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x40100393, 0x16, 0x1d7, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_prewarn, cursor, 0x1e7fu);
    if (m_btn_prewarn) { connect(m_btn_prewarn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPrewarnClicked())); items.push_back(m_btn_prewarn); }
    m_btn_prewarn_sel = ControlCreator::CreateButton(kScrCarDriveAssist, 0x40100398, 0x16, 0x21b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_prewarn_sel, cursor, 0x1e7fu);
    if (m_btn_prewarn_sel) { connect(m_btn_prewarn_sel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPrewarnSelectClicked())); items.push_back(m_btn_prewarn_sel); }
    m_btn_low_dist = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003a0, 0x16, 0x25f, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_low_dist, cursor, 0x24b2u);
    if (m_btn_low_dist) { connect(m_btn_low_dist, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnLowDistanceClicked())); items.push_back(m_btn_low_dist); }

    // 9..10: City Emergency Braking
    items.push_back(new ListElem(MakeHdr(0x2a3, 0x401003a5, 0x9c, 0x451000da, 0x283cu), 10));
    m_btn_city = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003a6, 0x16, 0x2e7, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_city, cursor, 0x1ec8u);
    if (m_btn_city) { connect(m_btn_city, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnCitySystemActiveClicked())); items.push_back(m_btn_city); }

    // 11..13: Side Assist
    items.push_back(new ListElem(MakeHdr(0x32b, 0x401003ab, 0x9e, 0x451000dc, 0x2ad7u), 10));
    m_btn_side_active = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003ac, 0x16, 0x36f, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_side_active, cursor, 0x1ec8u);
    if (m_btn_side_active) { connect(m_btn_side_active, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnSideSystemActiveClicked())); items.push_back(m_btn_side_active); }
    m_btn_brightness = ControlCreator::CreateButton(kScrCarDriveAssist, 0x401003bb, 0x16, 0x3b3, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_brightness, cursor, 0x25b2u);
    if (m_btn_brightness) { connect(m_btn_brightness, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBrightnessClicked())); items.push_back(m_btn_brightness); }

    // 14..16: Blind Spot
    items.push_back(new ListElem(MakeHdr(0x3f7, 0x401003c2, 0xa2, 0x451000e0, 0x27d6u), 10));
    m_btn_blind_active = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003c3, 0x16, 0x43b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_blind_active, cursor, 0x1ec8u);
    if (m_btn_blind_active) { connect(m_btn_blind_active, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBlindSystemActiveClicked())); items.push_back(m_btn_blind_active); }
    m_btn_warn_sound = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003c8, 0x16, 0x47f, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_warn_sound, cursor, 0x22deu);
    if (m_btn_warn_sound) { connect(m_btn_warn_sound, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnWarningSoundClicked())); items.push_back(m_btn_warn_sound); }

    // 17..21: Lane Assist
    items.push_back(new ListElem(MakeHdr(0x4c3, 0x401003cd, 0xa5, 0x451000e3, 0x298du), 10));
    m_btn_lane_active = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003ce, 0x16, 0x507, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_lane_active, cursor, 0x1ec8u);
    if (m_btn_lane_active) { connect(m_btn_lane_active, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnLaneSystemActiveClicked())); items.push_back(m_btn_lane_active); }
    m_btn_middle_guid = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003d3, 0x16, 0x54b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_middle_guid, cursor, 0x2308u);
    if (m_btn_middle_guid) { connect(m_btn_middle_guid, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnMiddleGuidClicked())); items.push_back(m_btn_middle_guid); }
    m_btn_warn_str = ControlCreator::CreateButton(kScrCarDriveAssist, 0x401003d8, 0x16, 0x58f, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_warn_str, cursor, 0x2326u);
    if (m_btn_warn_str) { connect(m_btn_warn_str, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnWarnStrengthClicked())); items.push_back(m_btn_warn_str); }
    m_btn_vibration = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003e0, 0x16, 0x5d3, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_vibration, cursor, 0x2326u);
    if (m_btn_vibration) { connect(m_btn_vibration, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnVibrationClicked())); items.push_back(m_btn_vibration); }

    // 22..23: Fatigue / Driver Alert
    items.push_back(new ListElem(MakeHdr(0x617, 0x401003e5, 0xab, 0x451000e9, 0x2a34u), 10));
    m_btn_fatigue = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003e6, 0x16, 0x65b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_fatigue, cursor, 0x1ec8u);
    if (m_btn_fatigue) { connect(m_btn_fatigue, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnFatigueClicked())); items.push_back(m_btn_fatigue); }

    // 24..25: Proactive Occupant Protection
    items.push_back(new ListElem(MakeHdr(0x69f, 0x401003eb, 0xad, 0x451000eb, 0x2b6fu), 10));
    m_btn_precrash = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003ec, 0x16, 0x6e3, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_precrash, cursor, 0x1ec8u);
    if (m_btn_precrash) { connect(m_btn_precrash, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPreSystemActiveClicked())); items.push_back(m_btn_precrash); }

    // 26..29: Pedestrian / Road Sign
    items.push_back(new ListElem(MakeHdr(0x727, 0x401003f1, 0xaf, 0x451000ed, 0x2a25u), 10));
    m_btn_roadsign = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003f2, 0x16, 0x76b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_roadsign, cursor, 0x1ec8u);
    if (m_btn_roadsign) { connect(m_btn_roadsign, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnRoadSignClicked())); items.push_back(m_btn_roadsign); }
    m_btn_ped_active = ControlCreator::CreateSelectButton(kScrCarDriveAssist, 0x401003f7, 0x16, 0x7af, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_ped_active, cursor, 0x1ec8u);
    if (m_btn_ped_active) { connect(m_btn_ped_active, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPedestrianActiveClicked())); items.push_back(m_btn_ped_active); }
    m_btn_ped_timing = ControlCreator::CreateButton(kScrCarDriveAssist, 0x401003fc, 0x16, 0x7f3, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_ped_timing, cursor, 0x1e7fu);
    if (m_btn_ped_timing) { connect(m_btn_ped_timing, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPedestrianClicked())); items.push_back(m_btn_ped_timing); }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x40100376, 0x40100404, 0x44, -3);
    AddChild(m_list);
}

VCarDriveAssistantPage::~VCarDriveAssistantPage() {}

// 0x00353064 VCarDriveAssistantPage::Start
void VCarDriveAssistantPage::Start() {
    VBasePage::Start();
    UpdateListDisplay();
    UpdateData();
}

void VCarDriveAssistantPage::Resume() {
    VBasePage::Resume();
    UpdateListDisplay();
    UpdateData();
}

// 0x00351f24 VCarDriveAssistantPage::UpdateListDisplay
void VCarDriveAssistantPage::UpdateListDisplay() {
    if (!m_list) return;
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool any_adapt = diag->AdaptationBit(0x00, 0) || diag->AdaptationBit(0x03, 0) ||
                           diag->AdaptationBit(0x05, 0) || diag->AdaptationBit(0x04, 0) ||
                           diag->AdaptationBit(0x1c, 0) || diag->AdaptationBit(0x23, 0) ||
                           diag->AdaptationBit(0x2f, 0);
    if (!any_adapt) {
        VDisplayProxy::Instance()->RemovePage(kScrCarDriveAssist);
        return;
    }
    const bool acc = diag->AdaptationBit(0x00, 0) && (car.fsg[0x44].status || car.fsg[0x43].status || car.fsg[0x42].status);
    const bool front = diag->AdaptationBit(0x03, 0) && (car.fsg[0x41].status || car.fsg[0x4f].status);
    const bool side = diag->AdaptationBit(0x05, 0) && car.fsg[0x69].status != 0;
    const bool blind = diag->AdaptationBit(0x05, 0) && car.fsg[0x6a].status != 0;
    const bool lane = diag->AdaptationBit(0x04, 0) && (car.fsg[0x6b].status || car.fsg[0x6c].status);
    const bool fatigue = diag->AdaptationBit(0x1c, 0) && car.fsg[0x6d].status != 0;
    const bool precrash = diag->AdaptationBit(0x23, 0) && car.fsg[0x6e].status != 0;
    const bool ped = diag->AdaptationBit(0x2f, 0) && (car.fsg[0x6f].status || car.fsg[0x70].status);

    for (int i = 0; i < 4; ++i) { if (acc) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 4; i < 9; ++i) { if (front) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 9; i < 11; ++i) { if (front) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 11; i < 14; ++i) { if (side) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 14; i < 17; ++i) { if (blind) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 17; i < 22; ++i) { if (lane) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 22; i < 24; ++i) { if (fatigue) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 24; i < 26; ++i) { if (precrash) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    for (int i = 26; i < 30; ++i) { if (ped) m_list->RestoreItem(i, false); else m_list->RemoveItem(i, false); }
    m_list->UpdateList();
    if (m_list->GetDisplayedItemCount() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarDriveAssist);
    }
}

// 0x00353518 VCarDriveAssistantPage::UpdateData
void VCarDriveAssistantPage::UpdateData() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_btn_last_dist) m_btn_last_dist->SetSelectIndex(car.daAccLastDist ? 1 : 0);
    if (m_btn_front_active) m_btn_front_active->SetSelectIndex(car.daFrontActive ? 1 : 0);
    if (m_btn_prewarn) m_btn_prewarn->SetSelectIndex(car.daFrontAdvWarn ? 1 : 0);
    if (m_btn_low_dist) m_btn_low_dist->SetSelectIndex(car.daFrontDistWarn ? 1 : 0);
    if (m_btn_city) m_btn_city->SetSelectIndex(car.daFrontCity ? 1 : 0);
    if (m_btn_side_active) m_btn_side_active->SetSelectIndex(car.daSideActive ? 1 : 0);
    if (m_btn_blind_active) m_btn_blind_active->SetSelectIndex(car.daBlindActive ? 1 : 0);
    if (m_btn_warn_sound) m_btn_warn_sound->SetSelectIndex(car.daBlindSound ? 1 : 0);
    if (m_btn_lane_active) m_btn_lane_active->SetSelectIndex(car.daLaneActive ? 1 : 0);
    if (m_btn_middle_guid) m_btn_middle_guid->SetSelectIndex(car.daLaneGuidance ? 1 : 0);
    if (m_btn_fatigue) m_btn_fatigue->SetSelectIndex(car.daFatigue ? 1 : 0);
    if (m_btn_precrash) m_btn_precrash->SetSelectIndex(car.daPreCrash ? 1 : 0);
    if (m_btn_roadsign) m_btn_roadsign->SetSelectIndex(car.daRoadSign ? 1 : 0);
    if (m_btn_ped_active) m_btn_ped_active->SetSelectIndex(car.daPedActive ? 1 : 0);
    UpdateDropdowns();
}

void VCarDriveAssistantPage::UpdateDropdowns() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    static const uint32_t kDistStr[5] = {0x2072, 0x208e, 0x20be, 0x20ed, 0x2115};
    static const uint32_t kProgStr[4] = {0x215b, 0x217e, 0x21a8, 0x21cf};
    static const uint32_t kPreStr[4] = {0x1ec8, 0x1f17, 0x1f26, 0x1f58};
    static const uint32_t kStrStr[3] = {0x22de, 0x2308, 0x2326};
    if (m_btn_dist) m_btn_dist->SetText(1, kDistStr[car.daAccDist < 5 ? car.daAccDist : 0]);
    if (m_btn_drive_prog) m_btn_drive_prog->SetText(1, kProgStr[car.daAccProgram < 4 ? car.daAccProgram : 0]);
    if (m_btn_prewarn_sel) m_btn_prewarn_sel->SetText(1, kPreStr[car.daFrontPrewarn < 4 ? car.daFrontPrewarn : 0]);
    if (m_btn_warn_str) m_btn_warn_str->SetText(1, kStrStr[car.daLaneWarnStr < 3 ? car.daLaneWarnStr : 0]);
    if (m_btn_ped_timing) m_btn_ped_timing->SetText(1, kPreStr[car.daPedTiming < 4 ? car.daPedTiming : 0]);
}

bool VCarDriveAssistantPage::CheckOperable(unsigned fsg_id, unsigned adapt_idx) {
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.drivingLock && !diag->AdaptationBit(adapt_idx, 2)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return false;
    }
    if (car.fsg[fsg_id].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[fsg_id].detail ? car.fsg[fsg_id].detail : 0x14);
        return false;
    }
    return car.fsg[fsg_id].status == 2;
}

void VCarDriveAssistantPage::OnBtnBackClicked() { VDisplayProxy::Instance()->RemovePage(kScrCarDriveAssist); }
void VCarDriveAssistantPage::OnBtnDriveProgramClicked() { if (CheckOperable(0x44, 0x00)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x84, (VBAPProxy::Instance()->GetCarStatus().daAccProgram + 1) % 4); }
void VCarDriveAssistantPage::OnBtnLastDistanceClicked() { if (CheckOperable(0x43, 0x00)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x83, VBAPProxy::Instance()->GetCarStatus().daAccLastDist == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnDistanceClicked() { if (CheckOperable(0x42, 0x00)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x82, (VBAPProxy::Instance()->GetCarStatus().daAccDist + 1) % 5); }
void VCarDriveAssistantPage::OnBtnFrontSystemActiveClicked() { if (CheckOperable(0x41, 0x03)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x85, VBAPProxy::Instance()->GetCarStatus().daFrontActive == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnPrewarnClicked() { if (CheckOperable(0x41, 0x03)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x86, VBAPProxy::Instance()->GetCarStatus().daFrontAdvWarn == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnPrewarnSelectClicked() { if (CheckOperable(0x41, 0x03)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x87, (VBAPProxy::Instance()->GetCarStatus().daFrontPrewarn + 1) % 4); }
void VCarDriveAssistantPage::OnBtnLowDistanceClicked() { if (CheckOperable(0x41, 0x03)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x88, VBAPProxy::Instance()->GetCarStatus().daFrontDistWarn == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnCitySystemActiveClicked() { if (CheckOperable(0x4f, 0x03)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0xa1, VBAPProxy::Instance()->GetCarStatus().daFrontCity == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnSideSystemActiveClicked() { if (CheckOperable(0x69, 0x05)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x89, VBAPProxy::Instance()->GetCarStatus().daSideActive == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnBrightnessClicked() { if (CheckOperable(0x69, 0x05)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8a, (VBAPProxy::Instance()->GetCarStatus().daSideBright % 5) + 1); }
void VCarDriveAssistantPage::OnBtnBlindSystemActiveClicked() { if (CheckOperable(0x6a, 0x05)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0xa2, VBAPProxy::Instance()->GetCarStatus().daBlindActive == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnWarningSoundClicked() { if (CheckOperable(0x6a, 0x05)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8b, VBAPProxy::Instance()->GetCarStatus().daBlindSound == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnLaneSystemActiveClicked() { if (CheckOperable(0x6b, 0x04)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8c, VBAPProxy::Instance()->GetCarStatus().daLaneActive == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnMiddleGuidClicked() { if (CheckOperable(0x6b, 0x04)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8d, VBAPProxy::Instance()->GetCarStatus().daLaneGuidance == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnWarnStrengthClicked() { if (CheckOperable(0x6c, 0x04)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8e, (VBAPProxy::Instance()->GetCarStatus().daLaneWarnStr + 1) % 3); }
void VCarDriveAssistantPage::OnBtnVibrationClicked() { if (CheckOperable(0x6c, 0x04)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8e, VBAPProxy::Instance()->GetCarStatus().daLaneWarnStr == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnFatigueClicked() { if (CheckOperable(0x6d, 0x1c)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8f, VBAPProxy::Instance()->GetCarStatus().daFatigue == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnPreSystemActiveClicked() { if (CheckOperable(0x6e, 0x23)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x92, VBAPProxy::Instance()->GetCarStatus().daPreCrash == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnRoadSignClicked() { if (CheckOperable(0x6f, 0x2f)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x94, VBAPProxy::Instance()->GetCarStatus().daRoadSign == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnPedestrianActiveClicked() { if (CheckOperable(0x70, 0x2f)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x94, VBAPProxy::Instance()->GetCarStatus().daPedActive == 0 ? 1 : 0); }
void VCarDriveAssistantPage::OnBtnPedestrianClicked() { if (CheckOperable(0x70, 0x2f)) VBAPProxy::Instance()->OnSetBAPScalarSetting(0x94, (VBAPProxy::Instance()->GetCarStatus().daPedTiming + 1) % 4); }
void VCarDriveAssistantPage::OnBtnDriveProgramItem1Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x84, 0); }
void VCarDriveAssistantPage::OnBtnDriveProgramItem2Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x84, 1); }
void VCarDriveAssistantPage::OnBtnDriveProgramItem3Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x84, 2); }
void VCarDriveAssistantPage::OnBtnDriveProgramItem4Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x84, 3); }
void VCarDriveAssistantPage::OnBtnDistanceItem1Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x82, 0); }
void VCarDriveAssistantPage::OnBtnDistanceItem2Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x82, 1); }
void VCarDriveAssistantPage::OnBtnDistanceItem3Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x82, 2); }
void VCarDriveAssistantPage::OnBtnDistanceItem4Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x82, 3); }
void VCarDriveAssistantPage::OnBtnDistanceItem5Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x82, 4); }
void VCarDriveAssistantPage::OnBtnPrewarningItem1Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x87, 0); }
void VCarDriveAssistantPage::OnBtnPrewarningItem2Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x87, 1); }
void VCarDriveAssistantPage::OnBtnPrewarningItem3Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x87, 2); }
void VCarDriveAssistantPage::OnBtnPrewarningItem4Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x87, 3); }
void VCarDriveAssistantPage::OnBtnWarnStrengthItem1Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8e, 0); }
void VCarDriveAssistantPage::OnBtnWarnStrengthItem2Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8e, 1); }
void VCarDriveAssistantPage::OnBtnWarnStrengthItem3Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x8e, 2); }
void VCarDriveAssistantPage::OnBtnPedestrianItem1Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x94, 0); }
void VCarDriveAssistantPage::OnBtnPedestrianItem2Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x94, 1); }
void VCarDriveAssistantPage::OnBtnPedestrianItem3Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x94, 2); }
void VCarDriveAssistantPage::OnBtnPedestrianItem4Clicked() { VBAPProxy::Instance()->OnSetBAPScalarSetting(0x94, 3); }

// 0x00355048 VCarDriveAssistantPage::ReceiveMsg
void VCarDriveAssistantPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarDriveAssist);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0x70) {
            UpdateListDisplay();
        } else if ((sel >= 0x7b && sel <= 0x8d) || sel == 0x9a || sel == 0x9b) {
            UpdateData();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
