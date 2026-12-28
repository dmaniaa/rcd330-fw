// Stock source: display/page/climate/vClimate_setup.cpp
#include "display/page/climate/vClimate_setup.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrClimateSetup = 0x20;

const uint32_t kAccentTags[21] = {
    0x42101a02, 0x42101a03, 0x42101a04, 0x42101a05, 0x42101a06, 0x42101a07,
    0x42101a08, 0x42101a09, 0x42101a0a, 0x42101a0e, 0x42101a0f, 0x42101a10,
    0x42101a47, 0x42101a48, 0x42101a49, 0x42101a4a, 0x42101a4b, 0x42101a4c,
    0x42101a4d, 0x42101a4e, 0x42101a4f,
};

uint32_t SetupAccentColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

const uint32_t kProfileStrIds[3] = {0xc52du, 0xc54bu, 0xc569u};

// 0x0029277c VClimateSetupPage::CreateScrollBar
Scrollbar* CreateClimateSetupScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x1000445, 0, 0x1000445, 0x1000445, 0, no_text, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x1000446, 0, 0x1000446, 0x1000446, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100003d, 0, 0x4100003d, 0x1000447, 0, no_text, 0, 0x4100003d);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42101a0b, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42101a0c, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42101a0d, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    track->SetSize(55, 402);
    IgdtButton* background = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100c33, 0, track, no_text, 0, 0);
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100c32, 0x40100c32, up, down, indicator, background, 0, 100, 6);
}

} // namespace

// 0x00294cac VClimateSetupPage::VClimateSetupPage
VClimateSetupPage::VClimateSetupPage()
    : m_dropdownProfile(0), m_list(0), m_title(0), m_backBtn(0), m_scrollbar(0), m_profileRow(0) {
    for (int i = 0; i < 6; ++i) m_toggles[i] = 0;
    for (int i = 0; i < 3; ++i) m_ddItems[i] = 0;
    for (int i = 0; i < 7; ++i) { m_rowOperable[i] = false; m_rowReason[i] = 6; }

    const uint32_t accent = SetupAccentColor();
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    // 0x00292b8c InitControl: profile dropdown
    CompositeItem* ddCursor = ControlCreator::CreateComposite(this, kScrClimateSetup, 0x40100c4f, 0x191, 0x3f, 0x1b9, 0x67, 3);
    CompositeBackground* bg1 = ControlCreator::CreateCompositeBackground(kScrClimateSetup, 0x40100c40, 0x191, 0x3f, 0x178, 0x47, 0);
    CompositeBackground* bg2 = ControlCreator::CreateCompositeBackground(kScrClimateSetup, 0x40100c45, 0x191, 0x83, 0x178, 0x47, 0);
    CompositeBackground* bg3 = ControlCreator::CreateCompositeBackground(kScrClimateSetup, 0x40100c4b, 0x191, 199, 0x178, 0x47, 0);
    CompositeItem* div1 = ControlCreator::CreateComposite(this, kScrClimateSetup, 0x40100c48, 0x19c, 0x84, 0x162, 2, 1);
    CompositeItem* div2 = ControlCreator::CreateComposite(this, kScrClimateSetup, 0x40100c4e, 0x19c, 200, 0x162, 2, 1);

    IgdtTextItem* dt1 = new IgdtTextItem(0x1d8, 0x46, 0, 0, 0x290, 0, 0, 0, 0, 0, 0, 0);
    IgdtTextItem* dt2 = new IgdtTextItem(0x1d8, 0x8a, 0, 0, 0x291, 0, 0, 0, 0, 0, 0, 0);
    IgdtTextItem* dt3 = new IgdtTextItem(0x1d8, 0xce, 0, 0, 0x292, 0, 0, 0, 0, 0, 0, 0);

    const uint32_t st1[4] = {0x30006be, 0x30006bf, 0, 0};
    const uint32_t st2[4] = {0x30006c1, 0x30006c2, 0, 0};
    const uint32_t st3[4] = {0x30006c4, 0x30006c5, 0, 0};
    VSelectButtonCtrl* di1 = new VSelectButtonCtrl(0x191, 0x3f, 0x178, 0x47, 0x40100c3e, 0x100044d, 0x40100c3f, 0x100044e, bg1, dt1, 0, 0, st1, 0);
    VSelectButtonCtrl* di2 = new VSelectButtonCtrl(0x191, 0x83, 0x178, 0x47, 0x40100c43, 0x100044f, 0x40100c44, 0x1000450, bg2, dt2, 0, 0, st2, div1);
    VSelectButtonCtrl* di3 = new VSelectButtonCtrl(0x191, 199, 0x178, 0x47, 0x40100c49, 0x1000451, 0x40100c4a, 0x1000452, bg3, dt3, 0, 0, st3, div2);
    m_ddItems[0] = di1;
    m_ddItems[1] = di2;
    m_ddItems[2] = di3;
    const char* ddSlots[3] = {
        SLOT(OnBtnDropdownProfileItem1Clicked()),
        SLOT(OnBtnDropdownProfileItem2Clicked()),
        SLOT(OnBtnDropdownProfileItem3Clicked()),
    };
    ItemContainer ddListItems;
    for (int i = 0; i < 3; ++i) {
        m_ddItems[i]->SetCursor(ddCursor);
        m_ddItems[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = m_ddItems[i]->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_ddItems[i], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, ddSlots[i]);
        ddListItems.push_back(m_ddItems[i]);
    }

    IgdtButton* btnProfileInDd = ControlCreator::CreateButton(kScrClimateSetup, 0x40100c36, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (btnProfileInDd) {
        btnProfileInDd->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = btnProfileInDd->GetTextItem(0)) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (IgdtTextItem* t1 = btnProfileInDd->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(btnProfileInDd, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnProfileClicked()));
        AddChild(btnProfileInDd);
    }

    StaticList* ddList = new StaticList(0x191, 0x3f, 0x178, 0x19b, ddListItems, 0, 0x40100c3c, 0, 0x44, -3);
    CompositeItem* ddBg = ControlCreator::CreateComposite(kScrClimateSetup, 0x40100c3d, 0x179, 0x28, 0x1a8, 0x142, 3);
    m_dropdownProfile = new VDropdownCtrl(3, ddList, 0x1000449, 0x100044a, ddBg, btnProfileInDd);
    m_dropdownProfile->SetDropDownType(1);
    m_dropdownProfile->ShowDropDown(false, 0, true);
    AddChild(m_dropdownProfile);

    // Headline + Back
    ControlCreator::CreateComposite(this, kScrClimateSetup, 0x40100c34, 0, 0x3d, 800, 0xc, 1);
    m_title = new IgdtTextItem(0x28d);
    AddChild(m_title);

    IgdtTextItem* const no_text = 0;
    m_backBtn = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000448, 0, no_text, 0, 0);
    connect(m_backBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_backBtn);

    ControlCreator::CreateComposite(this, kScrClimateSetup, 0x40100c30, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* listCursor = ControlCreator::CreateComposite(this, kScrClimateSetup, 0x40100c31, 0x16, 0x3f, 0x2f6, 0x47, 3);
    if (listCursor) listCursor->SetVisibility(false);

    ItemContainer rows;
    m_profileRow = ControlCreator::CreateButton(kScrClimateSetup, 0x40100c0c, 0x16, 0x3f, 0x2f6, 0x47, 1);
    if (m_profileRow) {
        m_profileRow->SetCursor(listCursor);
        m_profileRow->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t0 = m_profileRow->GetTextItem(0)) t0->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        if (IgdtTextItem* t1 = m_profileRow->GetTextItem(1)) t1->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
        connect(m_profileRow, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnProfileClicked()));
        rows.push_back(m_profileRow);
    }
    const uint32_t rowTags[6] = {
        0x40100c12, 0x40100c17, 0x40100c1c, 0x40100c21, 0x40100c26, 0x40100c2b
    };
    const int rowYs[6] = {0x83, 199, 0x10b, 0x14f, 0x193, 0x1d7};
    const char* rowSlots[6] = {
        SLOT(OnBtnAutomaticClicked()),
        SLOT(OnBtnHeaterClicked()),
        SLOT(OnBtnWindowHeaterClicked()),
        SLOT(OnBtnWindowClicked()),
        SLOT(OnBtnSteeringHeaterClicked()),
        SLOT(OnBtnSeatWheelHeaterClicked()),
    };
    for (int i = 0; i < 6; ++i) {
        m_toggles[i] = ControlCreator::CreateSelectButton(kScrClimateSetup, rowTags[i], 0x16, rowYs[i], 0x2f6, 0x47, 1);
        if (m_toggles[i]) {
            m_toggles[i]->SetCursor(listCursor);
            m_toggles[i]->SetTextColor(0xff1a1a1a, 0x66666666);
            if (IgdtTextItem* t = m_toggles[i]->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            connect(m_toggles[i], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, rowSlots[i]);
            rows.push_back(m_toggles[i]);
        }
    }

    m_scrollbar = CreateClimateSetupScrollbar();
    AddChild(m_scrollbar);
    connect(m_scrollbar, SIGNAL(SigScrollBarDisplayed(bool)), this, SLOT(OnScrollBarDisplayed(bool)));

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, rows, m_scrollbar, 0x40100c0b, 0x40100c30, 0x44, -3);
    AddChild(m_list);
    UpdateAllText();
    UpdatePageState();
}

VClimateSetupPage::~VClimateSetupPage() {}

// 0x0028e980 VClimateSetupPage::OnBtnBackClicked
void VClimateSetupPage::OnBtnBackClicked() {
    VBAPProxy::Instance()->UpdateClimateDisplayMode();
    VDisplayProxy::Instance()->RemovePage(kScrClimateSetup);
}

// 0x00291bd4 VClimateSetupPage::OnScrollBarDisplayed
void VClimateSetupPage::OnScrollBarDisplayed(bool visible) {
    hmi_wrapper_igdt_set_x(0x42101a1e, 0x32a);
    hmi_wrapper_igdt_set_x(0x42101a20, 0x32a);
    hmi_wrapper_igdt_set_x(0x42101a1f, 0x32a);
    hmi_wrapper_igdt_set_x(0x42101a21, 0x32a);
    if (!visible) {
        hmi_wrapper_igdt_set_x(0x40100c3b, 0x25);
        hmi_wrapper_igdt_set_x(0x421019b8, 0x2d5);
        hmi_wrapper_igdt_set_x(0x421019ba, 0x2d5);
        hmi_wrapper_igdt_set_x(0x421019b9, 0x2d0);
        hmi_wrapper_igdt_set_x(0x421019bb, 0x2d5);
        if (m_profileRow && m_profileRow->GetTextItem(1)) m_profileRow->GetTextItem(1)->SetX(0x1aa);
        if (m_dropdownProfile) m_dropdownProfile->SetDropDownType(1);
    } else {
        hmi_wrapper_igdt_set_x(0x40100c3b, 0);
        hmi_wrapper_igdt_set_x(0x421019b8, 0x28c);
        hmi_wrapper_igdt_set_x(0x421019ba, 0x28c);
        hmi_wrapper_igdt_set_x(0x421019b9, 0x287);
        hmi_wrapper_igdt_set_x(0x421019bb, 0x28c);
        if (m_profileRow && m_profileRow->GetTextItem(1)) m_profileRow->GetTextItem(1)->SetX(0x185);
        if (m_dropdownProfile) m_dropdownProfile->SetDropDownType(0);
    }
}

// 0x0028f3b0 VClimateSetupPage::UpdateAllText
void VClimateSetupPage::UpdateAllText() {
    if (m_title) m_title->SetText(0xc62au);
    if (m_profileRow) m_profileRow->SetText(0, 0xc4ddu);
    static const uint32_t kToggleStrIds[6] = {
        0xc359u, 0xc459u, 0xc6cau, 0xc3dcu, 0xc6bbu, 0xc587u
    };
    for (int i = 0; i < 6; ++i) {
        if (m_toggles[i]) m_toggles[i]->SetText(0, kToggleStrIds[i]);
    }
    static const uint32_t kDdStrIds[3] = {0xc53cu, 0xc55au, 0xc578u};
    for (int i = 0; i < 3; ++i) {
        if (m_ddItems[i]) m_ddItems[i]->SetText(0, kDdStrIds[i]);
    }
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_profileRow && car.climProfile < 3) {
        m_profileRow->SetText(1, kProfileStrIds[car.climProfile]);
    }
    if (m_dropdownProfile && car.climProfile < 3) {
        m_dropdownProfile->SetActive(car.climProfile);
    }
}

bool VClimateSetupPage::IsBlocked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(8, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return true;
    }
    if (!diag->AdaptationBit(8, 2) && car.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return true;
    }
    return false;
}

// 0x0029004c VClimateSetupPage::UpdatePageState
void VClimateSetupPage::UpdatePageState() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const unsigned fsgIds[7] = {0x3f, 0x3e, 0x3d, 0x3c, 0x3b, 0x3a, 0x3a};
    for (int i = 0; i < 7; ++i) {
        uint8_t st = car.fsg[fsgIds[i]].status;
        if (i == 0) st = 0; // stock 0x29004c: *param_2 = 0 (profile row hidden on this setup page)
        if (i == 6 && !car.climCfgFlags[0]) st = 0;
        m_rowOperable[i] = (st == 2);
        m_rowReason[i] = car.fsg[fsgIds[i]].detail;
        if (m_list) {
            if (st != 0) m_list->RestoreItem(i, false);
            else m_list->RemoveItem(i, false);
        }
        if (i == 0 && m_profileRow) {
            m_profileRow->SetVisibility(st != 0);
            if (st == 0 && m_dropdownProfile && m_dropdownProfile->IsVisible()) {
                m_dropdownProfile->ShowDropDown(false, 0, true);
            }
        } else if (i > 0 && m_toggles[i - 1]) {
            m_toggles[i - 1]->SetVisibility(st != 0);
            m_toggles[i - 1]->SetState(st == 2 ? 0 : 2);
        }
    }
    if (m_list) m_list->UpdateList();
    if (m_toggles[0]) m_toggles[0]->SetSelectIndex(car.climAutoRecirc != 0 ? 1 : 0);
    if (m_toggles[1]) m_toggles[1]->SetSelectIndex(car.climAutoAuxHeater != 0 ? 1 : 0);
    if (m_toggles[2]) m_toggles[2]->SetSelectIndex(car.climWinHeater != 0 ? 1 : 0);
    if (m_toggles[3]) m_toggles[3]->SetSelectIndex(car.climAutoWinHeater != 0 ? 1 : 0);
    if (m_toggles[4]) m_toggles[4]->SetSelectIndex(car.climSwHeater[0] != 0 ? 1 : 0);
    if (m_toggles[5]) m_toggles[5]->SetSelectIndex(car.climSwSyncSeat != 0 ? 1 : 0);
    if (m_profileRow && car.climProfile < 3) {
        m_profileRow->SetText(1, kProfileStrIds[car.climProfile]);
    }
    if (m_dropdownProfile && car.climProfile < 3) {
        m_dropdownProfile->SetActive(car.climProfile);
    }
}

void VClimateSetupPage::SelectProfile(uint8_t profile) {
    if (IsBlocked()) return;
    if (m_dropdownProfile) {
        m_dropdownProfile->SetActive(profile);
        m_dropdownProfile->ShowDropDown(false, 0, true);
    }
    if (m_profileRow && profile < 3) {
        m_profileRow->SetText(1, kProfileStrIds[profile]);
    }
    VBAPProxy::Instance()->OnSetBAPClimateACSetup(profile);
}

// 0x002922b4 VClimateSetupPage::OnBtnProfileClicked
void VClimateSetupPage::OnBtnProfileClicked() {
    if (IsBlocked()) return;
    if (!m_rowOperable[0]) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_rowReason[0]);
    } else if (m_dropdownProfile) {
        const bool vis = m_dropdownProfile->IsVisible();
        m_dropdownProfile->ShowDropDown(!vis, 0, true);
    }
    VBAPProxy::Instance()->OnSetBAPClimateACSetup(VBAPProxy::Instance()->GetCarStatus().climProfile);
}

// 0x00292640 VClimateSetupPage::OnBtnDropdownProfileItem1Clicked
void VClimateSetupPage::OnBtnDropdownProfileItem1Clicked() { SelectProfile(0); }

// 0x00292500 VClimateSetupPage::OnBtnDropdownProfileItem2Clicked
void VClimateSetupPage::OnBtnDropdownProfileItem2Clicked() { SelectProfile(1); }

// 0x002923c0 VClimateSetupPage::OnBtnDropdownProfileItem3Clicked
void VClimateSetupPage::OnBtnDropdownProfileItem3Clicked() { SelectProfile(2); }

// 0x00292248 VClimateSetupPage::OnBtnAutomaticClicked
void VClimateSetupPage::OnBtnAutomaticClicked() {
    if (IsBlocked()) return;
    if (!m_rowOperable[1]) { VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_rowReason[1]); return; }
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().climAutoRecirc;
    if (cur <= 1) VBAPProxy::Instance()->OnSetBAPClimateAutoAirCirculation(cur == 0 ? 1 : 0);
}

// 0x002921dc VClimateSetupPage::OnBtnHeaterClicked
void VClimateSetupPage::OnBtnHeaterClicked() {
    if (IsBlocked()) return;
    if (!m_rowOperable[2]) { VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_rowReason[2]); return; }
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().climAutoAuxHeater;
    if (cur <= 1) VBAPProxy::Instance()->OnSetBAPClimateAutoAuxiliaryHeater(cur == 0 ? 1 : 0);
}

// 0x00292170 VClimateSetupPage::OnBtnWindowHeaterClicked
void VClimateSetupPage::OnBtnWindowHeaterClicked() {
    if (IsBlocked()) return;
    if (!m_rowOperable[3]) { VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_rowReason[3]); return; }
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().climWinHeater;
    if (cur <= 1) VBAPProxy::Instance()->OnSetBAPWindowHeaterOnOff(cur == 0 ? 1 : 0);
}

// 0x00292104 VClimateSetupPage::OnBtnWindowClicked
void VClimateSetupPage::OnBtnWindowClicked() {
    if (IsBlocked()) return;
    if (!m_rowOperable[4]) { VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_rowReason[4]); return; }
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().climAutoWinHeater;
    if (cur <= 1) VBAPProxy::Instance()->OnSetBAPClimateAutoWinHeater(cur == 0 ? 1 : 0);
}

void VClimateSetupPage::OnBtnSteeringHeaterClicked() {
    if (IsBlocked()) return;
    if (!m_rowOperable[5]) { VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_rowReason[5]); return; }
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().climSwHeater[0];
    if (cur <= 1) VBAPProxy::Instance()->OnSetBAPClimateSteeringWheelHeater(cur == 0 ? 1 : 0);
}

// 0x00292034 VClimateSetupPage::OnBtnSeatWheelHeaterClicked
void VClimateSetupPage::OnBtnSeatWheelHeaterClicked() {
    if (IsBlocked()) return;
    if (!m_rowOperable[6]) { VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_rowReason[6]); return; }
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().climSwSyncSeat;
    if (cur <= 1) VBAPProxy::Instance()->OnSetBAPClimateSeatWheelHeater(cur == 0 ? 1 : 0);
}

void VClimateSetupPage::Start() {
    VBasePage::Start();
    UpdateAllText();
    UpdatePageState();
}

void VClimateSetupPage::Resume() {
    VBasePage::Resume();
    UpdateAllText();
    UpdatePageState();
}

void VClimateSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || (sel >= 0x27 && sel <= 0x2b) || sel == 0x3f || sel == 0x40 || sel == 0x61) {
            UpdatePageState();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
