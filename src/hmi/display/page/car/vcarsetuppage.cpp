// Stock source: display/page/car/vcarsetuppage.cpp
#include "display/page/car/vcarsetuppage.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/slider.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarSetup = 0x17;

const uint32_t kAccentTags[21] = {
    0x421014f9, 0x421014fa, 0x421014fb,
    0x421014e7, 0x421014e8, 0x421014e9, 0x421014ea, 0x421014eb, 0x421014ec, 0x421014ed, 0x421014ee, 0x421014ef,
    0x42101538, 0x42101539, 0x4210153a, 0x4210153b, 0x4210153c, 0x4210153d, 0x4210153e, 0x4210153f, 0x42101540,
};

// 0x002f0edc VCarSetupPage::GetSetupScrollBar
Scrollbar* CreateCarSetupScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x10003b2, 0, 0x10003b2, 0x10003b2, 0, no_text, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x10003b3, 0, 0x10003b3, 0x10003b3, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x41000025, 0, 0x41000025, 0x10003b4, 0, no_text, 0, 0x41000025);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x421014fc, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x421014fd, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x421014fe, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    track->SetSize(55, 402);
    IgdtButton* background = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100a8c, 0, track, no_text, 0, 0);
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100a8b, 0x40100a8b, up, down, indicator, background, 0, 100, 6);
}

void StyleRow(IgdtButton* btn, ItemBase* cursor, uint32_t text_id) {
    if (!btn) return;
    btn->SetCursor(cursor);
    if (text_id != 0) btn->SetText(0, text_id);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* txt = btn->GetTextItem(0)) {
        txt->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x002f12f8 VCarSetupPage::VCarSetupPage
VCarSetupPage::VCarSetupPage()
    : m_static_list(0),
      m_scrollbar(0),
      m_btn_back(0),
      m_dropdown(0),
      m_escoff_popup_bg(0),
      m_escoff_popup_divider(0),
      m_escoff_btn_ok(0),
      m_escoff_btn_cancel(0),
      m_esc_popup_shown(false),
      m_pers_active_cached(false),
      m_esc_status(3),
      m_esc_tc_type(0) {
    for (int i = 0; i < 15; ++i) m_rows[i] = 0;
    for (int i = 0; i < 5; ++i) m_dd_btns[i] = 0;

    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    m_scrollbar = CreateCarSetupScrollbar();
    AddChild(m_scrollbar);

    CompositeBackground* list_cursor = ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100a83, 0x16, 0x3f, 0x2ad, 0x47, 3);
    if (list_cursor) list_cursor->SetVisibility(false);
    CompositeBackground* dd_cursor = ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100aa8, 0x16c, 0x3f, 0x154, 0x47, 3);
    if (dd_cursor) dd_cursor->SetVisibility(false);

    static const uint32_t kRowTags[15] = {
        0x40100a35, 0x40100a3c, 0x40100a41, 0x40100a46, 0x40100a4b,
        0x40100a50, 0x40100a55, 0x40100a5a, 0x40100a5f, 0x40100a64,
        0x40100a69, 0x40100a6e, 0x40100a73, 0x40100a78, 0x40100a7d,
    };
    static const uint32_t kRowStrings[15] = {
        0x20d34, 0xa700, 0x1afad, 0xa649, 0xa63a,
        0xa6b5,  0xa6d3, 0xa6e2,  0xa6f1, 0xa75c,
        0xa6c4,  0xa76b, 0xa66a,  0xa722, 0xa6a6,
    };
    static const char* const kRowSlots[15] = {
        SLOT(OnBtnEscClicked()),
        SLOT(OnBtnTireClicked()),
        SLOT(OnBtnDiverClicked()),
        SLOT(OnBtnPdcClicked()),
        SLOT(OnBtnDrivingClicked()),
        SLOT(OnBtnLightClicked()),
        SLOT(OnBtnSightClicked()),
        SLOT(OnBtnOpenCloseClicked()),
        SLOT(OnBtnSeatsClicked()),
        SLOT(OnBtnMfaClicked()),
        SLOT(OnBtnClimateClicked()),
        SLOT(OnBtnTimeDateClicked()),
        SLOT(OnBtnUnitClicked()),
        SLOT(OnBtnServiceClicked()),
        SLOT(OnBtnFactoryClicked()),
    };

    ItemContainer items;
    for (int i = 0; i < 15; ++i) {
        m_rows[i] = ControlCreator::CreateButton(kScrCarSetup, kRowTags[i], 0x16, 0x3f + i * 0x44, 0x2ad, 0x47, 1);
        StyleRow(m_rows[i], list_cursor, kRowStrings[i]);
        if (i == 0 && m_rows[0]) {
            if (IgdtTextItem* sub = m_rows[0]->GetTextItem(1)) {
                sub->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
            }
            m_rows[0]->SetText(1, 0x20d16);
        }
        if (m_rows[i]) {
            connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kRowSlots[i]);
            items.push_back(m_rows[i]);
        }
    }

    m_static_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x40100a34, 0x40100a82, 0x44, -3);
    AddChild(m_static_list);

    m_btn_back = ControlCreator::CreateButton(this, kScrCarSetup, 0x40100a84, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) {
        connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnBtnBackClicked()));
    }
    ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100a8a, 0, 0x3d, 800, 0x0c, 1);
    hmi_wrapper_igdt_set_text_id(0x244, 0xa7b2);

    // ESC dropdown (hidden initially).
    CompositeBackground* sep[4] = {
        ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100a98, 0x177, 0x84, 0x13e, 2, 1),
        ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100a9d, 0x177, 0xc8, 0x13e, 2, 1),
        ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100aa2, 0x177, 0x10c, 0x13e, 2, 1),
        ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100aa7, 0x177, 0x150, 0x13e, 2, 1),
    };
    static const uint32_t kDdTags[5] = {0x40100a90, 0x40100a94, 0x40100a99, 0x40100a9e, 0x40100aa3};
    static const uint32_t kDdStrings[5] = {0x20d16, 0x20cf8, 0x2296, 0x20ce4, 0x22cf};
    static const char* const kDdSlots[5] = {
        SLOT(OnDropDownBtn1Clicked()),
        SLOT(OnDropDownBtn2Clicked()),
        SLOT(OnDropDownBtn3Clicked()),
        SLOT(OnDropDownBtn4Clicked()),
        SLOT(OnDropDownBtn5Clicked()),
    };
    ItemContainer dd_items;
    for (int i = 0; i < 5; ++i) {
        VSelectButtonCtrl* btn = ControlCreator::CreateSelectButton(kScrCarSetup, kDdTags[i], 0x16c, 0x3f + i * 0x44, 0x154, 0x47, 0);
        m_dd_btns[i] = btn;
        if (btn) {
            if (i >= 1) btn->SetDivider(sep[i - 1]);
            StyleRow(btn, dd_cursor, kDdStrings[i]);
            connect(btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kDdSlots[i]);
            dd_items.push_back(btn);
        }
    }
    StaticList* dd_list = new StaticList(0x16c, 0x3f, 0x178, 0x19b, dd_items, 0, 0x40100a8e, 0, 0x44, -3);
    CompositeBackground* dd_bg = ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100a8f, 0x154, 0x28, 0x184, 0x186, 3);
    m_dropdown = new VDropdownCtrl(5, dd_list, 0x10003b5, 0x10003b6, dd_bg, 0);
    m_dropdown->ShowDropDown(false, 0, true);

    ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100a82, 0, 0x3f, 800, 0x19b, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100761, 0, 0, 800, 0x1e0, 3);

    // ESC off confirmation overlay (hidden initially).
    m_escoff_popup_bg = ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100aa9, 0, 0, 800, 0x10c, 3);
    m_escoff_popup_divider = ControlCreator::CreateCompositeBackground(this, kScrCarSetup, 0x40100aaa, 0x4e, 0x3c, 0x283, 3, 1);
    m_escoff_btn_ok = ControlCreator::CreateButton(this, kScrCarSetup, 0x40100ab0, 400, 0x89, 0x149, 0x45, 1);
    if (m_escoff_btn_ok) {
        m_escoff_btn_ok->SetText(0, 0x314f);
        if (IgdtTextItem* t = m_escoff_btn_ok->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_escoff_btn_ok, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnESCOffOkClicked()));
    }
    m_escoff_btn_cancel = ControlCreator::CreateButton(this, kScrCarSetup, 0x40100aab, 0x47, 0x89, 0x149, 0x45, 1);
    if (m_escoff_btn_cancel) {
        m_escoff_btn_cancel->SetText(0, 0x312f);
        if (IgdtTextItem* t = m_escoff_btn_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_escoff_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnESCOffCancelClicked()));
    }
    AddChild(m_dropdown);

    ShowESCOffPopUp(false);
    hmi_wrapper_igdt_set_state(0x3000568, 1);
    hmi_wrapper_igdt_set_state(0x3000569, 1);
    hmi_wrapper_igdt_set_state(0x300056a, 1);
    hmi_wrapper_igdt_set_state(0x300056b, 1);
    UpdateListDisplay();
}

VCarSetupPage::~VCarSetupPage() {}

void VCarSetupPage::Start() {
    VBasePage::Start();
    UpdateListDisplay();
    UpdateValidVlue();
    UpdateEscTcSystemType();
    UpdateEscStatus();
}

void VCarSetupPage::Resume() {
    VBasePage::Resume();
    UpdateListDisplay();
    UpdateValidVlue();
    UpdateEscTcSystemType();
    UpdateEscStatus();
}

void VCarSetupPage::RefreshFromAdaptation() {
    UpdateListDisplay();
}

// 0x002f0c18 VCarSetupPage::OnScrollBarDisplayed
void VCarSetupPage::OnScrollBarDisplayed(bool visible) {
    if (!visible) {
        hmi_wrapper_igdt_set_x(0x40100a3b, 0x25);
        hmi_wrapper_igdt_set_x(0x4210145b, 0x2d5);
        hmi_wrapper_igdt_set_x(0x4210145d, 0x2d5);
        hmi_wrapper_igdt_set_x(0x4210145c, 0x2d0);
        hmi_wrapper_igdt_set_x(0x4210145e, 0x2d5);
        if (m_rows[0] && m_rows[0]->GetTextItem(1)) m_rows[0]->GetTextItem(1)->SetX(0x1aa);
        if (m_dropdown) m_dropdown->SetDropDownType(1);
    } else {
        hmi_wrapper_igdt_set_x(0x40100a3b, 0);
        hmi_wrapper_igdt_set_x(0x4210145b, 0x28c);
        hmi_wrapper_igdt_set_x(0x4210145d, 0x28c);
        hmi_wrapper_igdt_set_x(0x4210145c, 0x287);
        hmi_wrapper_igdt_set_x(0x4210145e, 0x28c);
        if (m_rows[0] && m_rows[0]->GetTextItem(1)) m_rows[0]->GetTextItem(1)->SetX(0x185);
        if (m_dropdown) m_dropdown->SetDropDownType(0);
    }
}

// 0x002ee1c0 VCarSetupPage::ShowESCOffPopUp
void VCarSetupPage::ShowESCOffPopUp(bool show) {
    m_esc_popup_shown = show;
    hmi_wrapper_igdt_set_branch(0x10003c1, show ? 1 : 0);
}

// 0x002eeefc VCarSetupPage::UpdateListDisplay
void VCarSetupPage::UpdateListDisplay() {
    if (!m_static_list) return;
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_pers_active_cached = car.persActive;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();

    bool show[15] = {};
    int reset_count = (region == 1 || region == 2) ? 8 : 6;

    show[0] = diag->AdaptationBit(0x26, 0); // ESC
    show[1] = diag->AdaptationBit(0x0b, 0); // Tires
    show[2] = diag->AdaptationBit(0x0f, 0) && car.persActive; // Personalization
    show[3] = diag->AdaptationBit(0x02, 0); // Parking & maneuvering
    if (!show[3]) --reset_count;

    show[4] = diag->AdaptationBit(0x00, 0) || diag->AdaptationBit(0x03, 0) ||
              diag->AdaptationBit(0x05, 0) || diag->AdaptationBit(0x04, 0) ||
              diag->AdaptationBit(0x1c, 0) || diag->AdaptationBit(0x23, 0) ||
              diag->AdaptationBit(0x2f, 0); // Assistance systems
    if (!show[4]) --reset_count;

    show[5] = diag->AdaptationBit(0x01, 0) || (region != 0 && diag->AdaptationBit(0x06, 0)); // Lights
    if (!show[5]) --reset_count;

    show[6] = diag->AdaptationBit(0x21, 0) || diag->AdaptationBit(0x0c, 0); // Mirrors & wipers
    if (!show[6]) --reset_count;

    show[7] = diag->AdaptationBit(0x07, 0) || diag->AdaptationBit(0x0f, 0); // Opening & closing
    if (!show[7]) --reset_count;

    show[8] = diag->AdaptationBit(0x0e, 0); // Seats
    if (!show[8] && region == 1) --reset_count;

    show[9] = diag->AdaptationBit(0x0a, 0); // Instrument cluster (MFA)
    if (!show[9]) --reset_count;

    show[10] = diag->AdaptationBit(0x08, 0) && car.climatronicMode == 0; // Climate
    if (!show[10]) --reset_count;

    show[11] = diag->AdaptationBit(0x14, 0); // Time & date
    show[12] = diag->AdaptationBit(0x17, 0); // Units
    show[13] = diag->AdaptationBit(0x0d, 0); // Service
    show[14] = reset_count > 0;              // Factory settings

    if (region == 0) {
        show[2] = false;
        show[4] = false;
        show[8] = false;
    }

    for (int i = 0; i < 15; ++i) {
        if (show[i]) m_static_list->RestoreItem(i, false);
        else m_static_list->RemoveItem(i, false);
    }
    m_static_list->UpdateList();
    OnScrollBarDisplayed(m_static_list->GetDisplayedItemCount() > 6);
    if (m_static_list->GetDisplayedItemCount() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarSetup);
    }
}

void VCarSetupPage::CheckFeatureAndPush(const unsigned* fsg_ids, unsigned count,
                                        uint8_t target_screen, unsigned adapt_idx) {
    VDiagProxy* diag = VDiagProxy::Instance();
    const bool kl15 = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    if (!kl15 && !diag->AdaptationBit(adapt_idx, 1)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(3);
        return;
    }
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    bool any_op = false;
    bool any_restricted = false;
    uint8_t first_detail = 0;
    for (unsigned i = 0; i < count; ++i) {
        const uint8_t st = car.fsg[fsg_ids[i]].status;
        if (st == 2) any_op = true;
        else if (st == 1) {
            any_restricted = true;
            if (first_detail == 0) first_detail = car.fsg[fsg_ids[i]].detail;
        }
    }
    if (any_op) {
        VDisplayProxy::Instance()->PushPage(target_screen);
        return;
    }
    if (any_restricted) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(first_detail ? first_detail : 0x14);
    }
}

void VCarSetupPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarSetup);
}

// 0x002eb420 VCarSetupPage::OnBtnEscClicked
void VCarSetupPage::OnBtnEscClicked() {
    VDiagProxy* diag = VDiagProxy::Instance();
    const bool kl15 = VPowerProxy::Instance()->GetIgnitionStatus() != 0;
    if (!kl15 && !diag->AdaptationBit(0x26, 1)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(3);
        return;
    }
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.drivingLock && !diag->AdaptationBit(0x26, 2)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return;
    }
    if (car.fsg[0x86].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[0x86].detail ? car.fsg[0x86].detail : 0x14);
        return;
    }
    if (car.fsg[0x86].status != 2) return;
    if (!m_dropdown) return;
    if (!m_dropdown->IsVisible()) {
        if (m_static_list) m_static_list->ClearCursor();
        m_dropdown->ShowDropDown(true, 0, true);
    } else {
        m_dropdown->ShowDropDown(false, 0, true);
    }
}

// 0x002eb690 VCarSetupPage::OnBtnTireClicked
void VCarSetupPage::OnBtnTireClicked() {
    const unsigned fsg[] = {0x0b};
    CheckFeatureAndPush(fsg, 1, 0x1b, 0x0b);
}

void VCarSetupPage::OnBtnDiverClicked() {
    const unsigned fsg[] = {0x74, 0x85};
    CheckFeatureAndPush(fsg, 2, 0x11, 0x0f);
}

// 0x002eb900 VCarSetupPage::OnBtnPdcClicked
void VCarSetupPage::OnBtnPdcClicked() {
    if (VDiagProxy::Instance()->HasParkingAid()) {
        VDisplayProxy::Instance()->PushPage(0x10);
        return;
    }
    const unsigned fsg[] = {0x2e, 0x2d, 0x7b, 0x81};
    CheckFeatureAndPush(fsg, 4, 0x10, 0x02);
}

// 0x002ec8c8 VCarSetupPage::OnBtnDrivingClicked
void VCarSetupPage::OnBtnDrivingClicked() {
    const unsigned fsg[] = {0x44, 0x43, 0x42, 0x41, 0x4f, 0x69, 0x6a, 0x6b, 0x6c, 0x71, 0x6d, 0x6e, 0x6f, 0x70, 0x72, 0x73};
    CheckFeatureAndPush(fsg, sizeof(fsg) / sizeof(fsg[0]), 0x09, 0x00);
}

// 0x002ebda0 VCarSetupPage::OnBtnLightClicked
void VCarSetupPage::OnBtnLightClicked() {
    const unsigned fsg[] = {0x0e, 0x0d, 0x0c, 0x14, 0x13, 0x12, 0x11, 0x10, 0x0f};
    CheckFeatureAndPush(fsg, sizeof(fsg) / sizeof(fsg[0]), 0x58, 0x01);
}

// 0x002ec06c VCarSetupPage::OnBtnSightClicked
void VCarSetupPage::OnBtnSightClicked() {
    const unsigned fsg[] = {0x11, 0x10, 0x0f, 0x53, 0x54, 0x52};
    CheckFeatureAndPush(fsg, sizeof(fsg) / sizeof(fsg[0]), 0x18, 0x21);
}

// 0x002ecfbc VCarSetupPage::OnBtnOpenCloseClicked
void VCarSetupPage::OnBtnOpenCloseClicked() {
    const unsigned fsg[] = {0x15, 0x14, 0x13, 0x12, 0x83, 0x77, 0x64};
    CheckFeatureAndPush(fsg, sizeof(fsg) / sizeof(fsg[0]), 0x0f, 0x07);
}

// 0x002ed434 VCarSetupPage::OnBtnSeatsClicked
void VCarSetupPage::OnBtnSeatsClicked() {
    const unsigned fsg[] = {0x52, 0x53, 0x54};
    CheckFeatureAndPush(fsg, 3, 0x15, 0x0e);
}

// 0x002ed70c VCarSetupPage::OnBtnMfaClicked
void VCarSetupPage::OnBtnMfaClicked() {
    const unsigned fsg[] = {0x1d, 0x1c, 0x1b};
    CheckFeatureAndPush(fsg, 3, 0x0e, 0x0a);
}

// 0x002ed8f4 VCarSetupPage::OnBtnClimateClicked
void VCarSetupPage::OnBtnClimateClicked() {
    if (!VBAPProxy::Instance()->GetCarStatus().climCfgFlags[1]) return;
    const unsigned fsg[] = {0x3a};
    CheckFeatureAndPush(fsg, 1, 0x08, 0x08);
}

// 0x002ed9c0 VCarSetupPage::OnBtnTimeDateClicked
void VCarSetupPage::OnBtnTimeDateClicked() {
    const unsigned fsg[] = {0x48, 0x47, 0x45};
    CheckFeatureAndPush(fsg, 3, 0xf2, 0x14);
}

// 0x002edba8 VCarSetupPage::OnBtnUnitClicked
void VCarSetupPage::OnBtnUnitClicked() {
    const unsigned fsg[] = {0x4d, 0x4c, 0x4b, 0x4a, 0x49};
    CheckFeatureAndPush(fsg, 5, 0xf1, 0x17);
}

// 0x002ede40 VCarSetupPage::OnBtnServiceClicked
void VCarSetupPage::OnBtnServiceClicked() {
    const unsigned fsg[] = {0x21, 0x20, 0x1f, 0x1e};
    CheckFeatureAndPush(fsg, 4, 0x16, 0x0d);
}

// 0x002ee078 VCarSetupPage::OnBtnFactoryClicked
void VCarSetupPage::OnBtnFactoryClicked() {
    if (VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(3);
        return;
    }
    VDisplayProxy::Instance()->PushPage(0x0b);
}

// 0x002ef638 VCarSetupPage::UpdateValidVlue
void VCarSetupPage::UpdateValidVlue() {
    if (!m_dropdown) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_esc_tc_type = car.escTcType;
    if (m_esc_tc_type == 0) {
        m_dropdown->ShowItem(0, car.escValid[0]);
        m_dropdown->ShowItem(1, car.escValid[1]);
        m_dropdown->ShowItem(2, false);
        m_dropdown->ShowItem(3, false);
        m_dropdown->ShowItem(4, false);
    } else {
        m_dropdown->ShowItem(0, car.escValid[0]);
        m_dropdown->ShowItem(1, car.escValid[1]);
        m_dropdown->ShowItem(2, car.escValid[2]);
        m_dropdown->ShowItem(3, car.escValid[4]);
        m_dropdown->ShowItem(4, car.escValid[3]);
    }
}

// 0x002ef82c VCarSetupPage::UpdateEscStatus
void VCarSetupPage::UpdateEscStatus() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_esc_status = car.escStatus;
    m_esc_tc_type = car.escTcType;
    if (m_rows[0]) {
        if (m_esc_tc_type == 0) {
            m_rows[0]->SetText(1, m_esc_status == 3 ? 0x20cf8u : 0x20d16u);
        } else {
            static const uint32_t kEscLabels[5] = {0x22cf, 0x2296, 0x2253, 0x221b, 0x20ce4};
            m_rows[0]->SetText(1, m_esc_status < 5 ? kEscLabels[m_esc_status] : 0x221bu);
        }
    }
    if (m_dropdown) {
        int active = (m_esc_status == 4) ? 3 : (m_esc_status == 0 ? 4 : (3 - static_cast<int>(m_esc_status)));
        if (active >= 0 && active < 5) m_dropdown->SetActive(active);
    }
}

// 0x002ef9c0 VCarSetupPage::UpdateEscTcSystemType
void VCarSetupPage::UpdateEscTcSystemType() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_esc_tc_type = car.escTcType;
    if (m_esc_tc_type == 0) {
        if (m_rows[0]) m_rows[0]->SetText(0, 0x20d34u);
        hmi_wrapper_igdt_set_state(0x3000568, 1);
        hmi_wrapper_igdt_set_state(0x3000569, 1);
        hmi_wrapper_igdt_set_state(0x300056a, 1);
        hmi_wrapper_igdt_set_state(0x300056b, 1);
        if (m_dd_btns[0]) m_dd_btns[0]->SetText(0, 0x20d07u);
        if (m_dd_btns[1]) m_dd_btns[1]->SetText(0, 0x20d25u);
    } else {
        if (m_rows[0]) m_rows[0]->SetText(0, 0x247au);
        hmi_wrapper_igdt_set_state(0x3000568, 0);
        hmi_wrapper_igdt_set_state(0x3000569, 0);
        hmi_wrapper_igdt_set_state(0x300056a, 0);
        hmi_wrapper_igdt_set_state(0x300056b, 0);
        if (m_dd_btns[0]) m_dd_btns[0]->SetText(0, 0x221bu);
        if (m_dd_btns[1]) m_dd_btns[1]->SetText(0, 0x2253u);
    }
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        if (m_esc_tc_type == 0) {
            hmi_wrapper_igdt_set_text_id(0x24c, 0x20d8cu);
            hmi_wrapper_igdt_set_text_id(0x24d, 0x20e3bu);
            hmi_wrapper_igdt_set_text_id(0x24e, 0x2c8u);
            if (m_escoff_popup_bg) m_escoff_popup_bg->SetSize(800, 0xe4);
            if (m_escoff_btn_ok) m_escoff_btn_ok->SetRelY(0x61);
            if (m_escoff_btn_cancel) m_escoff_btn_cancel->SetRelY(0x61);
        } else {
            hmi_wrapper_igdt_set_text_id(0x24c, 0x317fu);
            hmi_wrapper_igdt_set_text_id(0x24d, 0x3212u);
            hmi_wrapper_igdt_set_text_id(0x24e, 0x32a1u);
            if (m_escoff_popup_bg) m_escoff_popup_bg->SetSize(800, 0x10c);
            if (m_escoff_btn_ok) m_escoff_btn_ok->SetRelY(0x89);
            if (m_escoff_btn_cancel) m_escoff_btn_cancel->SetRelY(0x89);
        }
    } else {
        if (m_esc_tc_type == 0) {
            hmi_wrapper_igdt_set_text_id(0x24c, 0x20d8cu);
            hmi_wrapper_igdt_set_text_id(0x24d, 0x20e3bu);
            hmi_wrapper_igdt_set_text_id(0x24e, 0x20eecu);
        } else {
            hmi_wrapper_igdt_set_text_id(0x24c, 0x317fu);
            hmi_wrapper_igdt_set_text_id(0x24d, 0x3212u);
            hmi_wrapper_igdt_set_text_id(0x24e, 0x32a1u);
        }
        if (m_escoff_popup_bg) m_escoff_popup_bg->SetSize(800, 0x10c);
        if (m_escoff_btn_ok) m_escoff_btn_ok->SetRelY(0x89);
        if (m_escoff_btn_cancel) m_escoff_btn_cancel->SetRelY(0x89);
    }
}

void VCarSetupPage::DropDownItemClicked(int idx) {
    if (!m_dropdown) return;
    int active = (idx == -1) ? 4 : idx;
    m_dropdown->SetActive(active);
    m_esc_status = static_cast<uint8_t>(3 - idx);
    VBAPProxy::Instance()->OnsetBapEscStatus(m_esc_status);
    m_dropdown->ShowDropDown(false, 0, true);
}

void VCarSetupPage::OnDropDownBtn1Clicked() {
    DropDownItemClicked(0);
}

// 0x002eee3c VCarSetupPage::OnDropDownBtn2Clicked
void VCarSetupPage::OnDropDownBtn2Clicked() {
    if (m_esc_tc_type == 0) {
        if (m_dropdown) m_dropdown->ShowDropDown(false, 0, true);
        ShowESCOffPopUp(true);
        return;
    }
    DropDownItemClicked(1);
}

void VCarSetupPage::OnDropDownBtn3Clicked() {
    DropDownItemClicked(2);
}

void VCarSetupPage::OnDropDownBtn4Clicked() {
    DropDownItemClicked(-1);
}

// 0x002eed24 VCarSetupPage::OnDropDownBtn5Clicked
void VCarSetupPage::OnDropDownBtn5Clicked() {
    if (m_dropdown) m_dropdown->ShowDropDown(false, 0, true);
    ShowESCOffPopUp(true);
}

// 0x002eecec VCarSetupPage::OnESCOffOkClicked
void VCarSetupPage::OnESCOffOkClicked() {
    ShowESCOffPopUp(false);
    DropDownItemClicked(m_esc_tc_type == 0 ? 1 : 3);
}

void VCarSetupPage::OnESCOffCancelClicked() {
    ShowESCOffPopUp(false);
}

// 0x002f07ac VCarSetupPage::ReceiveMsg
void VCarSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x10) {
            UpdateEscStatus();
        } else if (sel == 0x25) {
            UpdateValidVlue();
        } else if (sel == 0xb8) {
            UpdateValidVlue();
            UpdateEscStatus();
            UpdateEscTcSystemType();
        } else if (sel == 0x0a) {
            if (IsActive() && VBAPProxy::Instance()->GetFsgChanged()) {
                VBAPProxy::Instance()->SetFsgChanged(false);
                UpdateListDisplay();
            }
            if (VBAPProxy::Instance()->GetCarStatus().fsg[0x86].status != 2 &&
                m_dropdown && m_dropdown->IsVisible()) {
                m_dropdown->ShowDropDown(false, 0, true);
            }
        } else if (sel == 0x0c || sel == 0x5b || sel == 0x5e || sel == 0x5f ||
                   sel == 0x61 || sel == 0x6e || sel == 0x70) {
            if (IsActive()) UpdateListDisplay();
        }
    } else if (msg.type == kDisplayMsgBap && msg.grp == 0xa2 && msg.sub == 9 && msg.len >= 2 &&
               msg.data[0] == 5) {
        if (IsActive()) {
            const bool active = VBAPProxy::Instance()->GetCarStatus().persActive;
            if (active != m_pers_active_cached) {
                m_pers_active_cached = active;
                UpdateListDisplay();
            }
        }
    } else if (msg.type == kDisplayMsgPower) {
        if (VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
            if (m_dropdown && m_dropdown->IsVisible()) m_dropdown->ShowDropDown(false, 0, true);
            if (m_esc_popup_shown) ShowESCOffPopUp(false);
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

bool VCarSetupPage::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (m_esc_popup_shown) {
        return VBasePage::DispatchIgdtTouch(tag, ev);
    }
    return VBasePage::DispatchIgdtTouch(tag, ev);
}

// 0x002ea7bc hmi_car_setup_event_handler
unsigned VCarSetupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    VCarSetupPage* page = static_cast<VCarSetupPage*>(VPageManager::Instance()->FindPage(kScrCarSetup));
    if (key == 7 && page) {
        page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(7) ? 1u : 0u;
    }
    if (key == 8 && page) {
        page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(8) ? 1u : 0u;
    }
    if (key == 6 && page) {
        page->RREPushHandler(state);
        return hmi_wrapper_igdt_release_key(6) ? 1u : 0u;
    }
    return 0;
}
