// Stock source: display/page/car/vcar_mfa.cpp
#include "display/page/car/vcar_mfa.h"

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
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarMfa = 0x0e;

const uint32_t kAccentTags[12] = {
    0x42100f02, 0x42100f03, 0x42100f04, 0x42100f05, 0x42100f06, 0x42100f07,
    0x42100f08, 0x42100f09, 0x42100f0a, 0x42100f14, 0x42100f15, 0x42100f16,
};

void StyleButton(IgdtButton* btn, ItemBase* cursor, uint32_t text_id) {
    if (!btn) return;
    btn->SetCursor(cursor);
    btn->SetText(0, text_id);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x002e29fc CreateCarSubScrollbar
Scrollbar* CreateCarMfaScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x10000f8, 0, 0x10000f8, 0x10000f8, 0, no_text, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x10000f9, 0, 0x10000f9, 0x10000f9, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x4100001d, 0, 0x4100001d, 0x10000fa, 0, no_text, 0, 0x4100001d);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x421005e3, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x421005e4, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x421005e5, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    track->SetSize(55, 402);
    IgdtButton* background = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100344, 0, track, no_text, 0, 0);
    Slider* indicator = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100343, 0x40100343, up, down, indicator, background, 0, 100, 6);
}

// 0x00297308 VCarMfaPage::VCarMfaPage
VCarMfaPage::VCarMfaPage()
    : m_btn_back(0),
      m_static_list(0),
      m_btn_reset_start(0),
      m_btn_reset_long(0),
      m_pop_reset(0),
      m_pop_cancel(0),
      m_pop_bg(0),
      m_pop_line(0),
      m_pop_txt1(0),
      m_pop_txt2(0),
      m_pop_txt3(0),
      m_popup_shown(false),
      m_reset_type(0) {
    for (int i = 0; i < 11; ++i) m_checks[i] = 0;
    for (int i = 0; i < 3; ++i) {
        m_opt_state[i] = 0;
        m_opt_detail[i] = 0;
    }

    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarMfa, 0x4010079c, 0, 0x3f, 800, 0x19b, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarMfa, 0x40100761, 0, 0, 800, 0x1e0, 3);
    m_btn_back = ControlCreator::CreateButton(this, kScrCarMfa, 0x4010079e, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) {
        connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    }
    ControlCreator::CreateCompositeBackground(this, kScrCarMfa, 0x401007a4, 0, 0x3d, 800, 0x0c, 1);
    hmi_wrapper_igdt_set_text_id(0x1bb, 0x95af);

    Scrollbar* sb = CreateCarMfaScrollbar();
    AddChild(sb);

    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarMfa, 0x4010079d, 0x16, 0x3f, 0x2ad, 0x47, 3);
    if (cursor) cursor->SetVisibility(false);

    IgdtTextItem* title = new IgdtTextItem(0x16, 0x3f, 0x2ad, 0x47, 0x1ad, 0, 0, 0, 0, 0x451001e7, 0x40100763, 0x40100763);
    title->SetText(0x9508);

    ItemContainer items;
    items.push_back(title);

    static const uint32_t kCheckTags[11] = {
        0x40100764, 0x40100768, 0x4010076c, 0x40100770, 0x40100774,
        0x40100778, 0x4010077c, 0x40100780, 0x40100784, 0x40100788, 0x4010078c,
    };
    static const uint32_t kCheckStrings[11] = {
        0x9162, 0x91b5, 0x9259, 0x92b3, 0x931a,
        0x935d, 0x93a9, 0x93d8, 0x9422, 0x94a3, 0x91fe,
    };
    static const char* const kCheckSlots[11] = {
        SLOT(OnBtnCurConClicked()),
        SLOT(OnBtnAvgConClicked()),
        SLOT(OnBtnRefuelAmountClick()),
        SLOT(OnBtnConConClicked()),
        SLOT(OnBtnEcoTipsClicked()),
        SLOT(OnBtnTravelTimeClicked()),
        SLOT(OnBtnDisTravelClicked()),
        SLOT(OnBtnAvgSpeedcked()),
        SLOT(OnBtnDigSpeedClicked()),
        SLOT(OnBtnSpeedWarningClicked()),
        SLOT(OnBtnOilTempClicked()),
    };

    for (int i = 0; i < 11; ++i) {
        m_checks[i] = ControlCreator::CreateSelectButton(kScrCarMfa, kCheckTags[i], 0x16, 0x83 + i * 0x44, 0x2ad, 0x47, 1);
        StyleButton(m_checks[i], cursor, kCheckStrings[i]);
        if (m_checks[i]) {
            connect(m_checks[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kCheckSlots[i]);
            items.push_back(m_checks[i]);
        }
    }

    m_btn_reset_start = ControlCreator::CreateButton(kScrCarMfa, 0x40100790, 0x16, 0x36f, 0x2ad, 0x47, 1);
    StyleButton(m_btn_reset_start, cursor, 0x4cb9);
    if (m_btn_reset_start) {
        connect(m_btn_reset_start, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnRestStartClicked()));
        items.push_back(m_btn_reset_start);
    }

    m_btn_reset_long = ControlCreator::CreateButton(kScrCarMfa, 0x40100796, 0x16, 0x3b3, 0x2ad, 0x47, 1);
    StyleButton(m_btn_reset_long, cursor, 0x4d54);
    if (m_btn_reset_long) {
        connect(m_btn_reset_long, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnResetLongClicked()));
        items.push_back(m_btn_reset_long);
    }

    m_static_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, sb, 0x40100762, 0x4010079c, 0x44, -3);
    AddChild(m_static_list);

    m_pop_bg = ControlCreator::CreateCompositeBackground(this, kScrCarMfa, 0x401007a5, 0, 0, 800, 0xbc, 3);
    m_pop_line = ControlCreator::CreateCompositeBackground(this, kScrCarMfa, 0x401007a6, 0x4e, 0x8c, 0x283, 3, 1);
    m_pop_reset = ControlCreator::CreateButton(this, kScrCarMfa, 0x401007ac, 400, 0x89, 0x149, 0x45, 1);
    if (m_pop_reset) {
        m_pop_reset->SetText(0, 0x958a);
        if (IgdtTextItem* t = m_pop_reset->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_pop_reset, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPopRestClicked()));
    }
    m_pop_cancel = ControlCreator::CreateButton(this, kScrCarMfa, 0x401007a7, 0x47, 0x89, 0x149, 0x45, 1);
    if (m_pop_cancel) {
        m_pop_cancel->SetText(0, 0x957b);
        if (IgdtTextItem* t = m_pop_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_pop_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPopCancelClicked()));
    }
    m_pop_txt1 = new IgdtTextItem(0x1be);
    m_pop_txt2 = new IgdtTextItem(0x1bf);
    m_pop_txt3 = new IgdtTextItem(0x1c0);
    AddChild(m_pop_txt1);
    AddChild(m_pop_txt2);
    AddChild(m_pop_txt3);

    ShowResetPopup(false, 0);
    UpdateViewOption();
    UpdateListInfo();
    UpdateListDisplay();
}

VCarMfaPage::~VCarMfaPage() {}

// 0x002954b8 VCarMfaPage::Start
void VCarMfaPage::Start() {
    VBasePage::Start();
    UpdateViewOption();
    UpdateListInfo();
    UpdateListDisplay();
    if (m_static_list) {
        m_static_list->UpdateList();
        m_static_list->ScrollTo(0);
    }
}

void VCarMfaPage::Resume() {
    VBasePage::Resume();
    UpdateViewOption();
    UpdateListInfo();
    UpdateListDisplay();
}

// 0x00296d64 VCarMfaPage::UpdateViewOption
void VCarMfaPage::UpdateViewOption() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_opt_state[0] = car.fsg[0x1d].status;
    m_opt_detail[0] = car.fsg[0x1d].detail;
    m_opt_state[1] = car.fsg[0x1c].status;
    m_opt_detail[1] = car.fsg[0x1c].detail;
    m_opt_state[2] = car.fsg[0x1b].status;
    m_opt_detail[2] = car.fsg[0x1b].detail;
}

// 0x002962c4 VCarMfaPage::UpdateListInfo
void VCarMfaPage::UpdateListInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    // Row order in StaticList (1..11): curCon(0), avgCon(1), refuel(2), convCon(10),
    // ecoTips(9), travelTime(3), distTravel(4), avgSpeed(5), digSpeed(6), speedWarn(7), oilTemp(8).
    static const int kFlagMap[11] = {0, 1, 2, 10, 9, 3, 4, 5, 6, 7, 8};
    for (int i = 0; i < 11; ++i) {
        if (m_checks[i]) {
            m_checks[i]->SetSelectIndex(car.mfaFlags[kFlagMap[i]] != 0 ? 1 : 0);
        }
    }
}

// 0x00295ac8 VCarMfaPage::UpdateListDisplay
void VCarMfaPage::UpdateListDisplay() {
    if (!m_static_list) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    // Map list indices 1..11 to mfaCfg indices:
    // opt[0] controls 1,2,3,6,7,8,9,10,11 via mfaCfg[0..8];
    // opt[1] controls 4 (mfaCfg[10]) and 5 (mfaCfg[9]);
    // opt[2] controls 12 and 13 (reset buttons).
    static const int kMainRows[9] = {1, 2, 3, 6, 7, 8, 9, 10, 11};
    for (int i = 0; i < 9; ++i) {
        if (m_opt_state[0] != 0 && car.mfaCfg[i]) m_static_list->RestoreItem(kMainRows[i], false);
        else m_static_list->RemoveItem(kMainRows[i], false);
    }
    if (m_opt_state[1] != 0 && car.mfaCfg[10]) m_static_list->RestoreItem(4, false);
    else m_static_list->RemoveItem(4, false);
    if (m_opt_state[1] != 0 && car.mfaCfg[9]) m_static_list->RestoreItem(5, false);
    else m_static_list->RemoveItem(5, false);
    if (m_opt_state[2] != 0) {
        m_static_list->RestoreItem(12, false);
        m_static_list->RestoreItem(13, false);
    } else {
        m_static_list->RemoveItem(12, false);
        m_static_list->RemoveItem(13, false);
    }
    m_static_list->UpdateList();
    if (m_static_list->GetDisplayedItemCount() < 2) {
        VDisplayProxy::Instance()->RemovePage(kScrCarMfa);
    }
}

// 0x002955cc VCarMfaPage::ShowResetPopup
void VCarMfaPage::ShowResetPopup(bool show, int reset_type) {
    m_popup_shown = show;
    m_reset_type = reset_type;
    if (!show) {
        if (m_static_list) m_static_list->SetRefreshTimer(true);
        hmi_wrapper_igdt_set_branch(0x1000290, 0);
        return;
    }
    if (m_static_list) m_static_list->SetRefreshTimer(false);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    int bg_h = 0x10c;
    int line_y = 0x8c;
    int btn_y = 0x89;
    if (reset_type == 1) {
        if (m_pop_txt1) m_pop_txt1->SetText(0xa929);
        if (lang == 1) {
            if (m_pop_txt2) m_pop_txt2->SetText("");
            if (m_pop_txt3) m_pop_txt3->SetText("");
            bg_h = 0xbc; line_y = 0x3c; btn_y = 0x39;
        } else if (lang == 2 || lang == 4) {
            if (m_pop_txt2) m_pop_txt2->SetText(0xa970);
            if (m_pop_txt3) m_pop_txt3->SetText("");
            bg_h = 0xe4; line_y = 100; btn_y = 0x61;
        } else {
            if (m_pop_txt2) m_pop_txt2->SetText(0xa970);
            if (m_pop_txt3) m_pop_txt3->SetText(0xa9c4);
        }
    } else {
        if (m_pop_txt1) m_pop_txt1->SetText(0xa812);
        if (lang == 1) {
            if (m_pop_txt2) m_pop_txt2->SetText("");
            if (m_pop_txt3) m_pop_txt3->SetText("");
            bg_h = 0xbc; line_y = 0x3c; btn_y = 0x39;
        } else if (lang != 0 && lang != 3) {
            if (m_pop_txt2) m_pop_txt2->SetText(0xa896);
            if (m_pop_txt3) m_pop_txt3->SetText("");
            bg_h = 0xe4; line_y = 100; btn_y = 0x61;
        } else {
            if (m_pop_txt2) m_pop_txt2->SetText(0xa896);
            if (m_pop_txt3) m_pop_txt3->SetText(0xa8fa);
        }
    }
    if (m_pop_bg) m_pop_bg->SetSize(800, bg_h);
    if (m_pop_line) m_pop_line->SetY(line_y);
    if (m_pop_reset) m_pop_reset->SetY(btn_y);
    if (m_pop_cancel) m_pop_cancel->SetY(btn_y);
    hmi_wrapper_igdt_set_branch(0x1000290, 1);
    if (m_static_list) m_static_list->UpdateList();
}

// 0x00296ef4 VCarMfaPage::CheckOperable
bool VCarMfaPage::CheckOperable(int option_idx) const {
    if (option_idx < 0 || option_idx >= 3) return false;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (!VDiagProxy::Instance()->AdaptationBit(0x0a, 1) && car.drivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return false;
    }
    if (m_opt_state[option_idx] == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_opt_detail[option_idx] ? m_opt_detail[option_idx] : 0x14);
        return false;
    }
    return true;
}

void VCarMfaPage::ToggleMfaOption(int option_idx, int mfa_idx) {
    if (!CheckOperable(option_idx)) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->OnSetBAPMfaOption(mfa_idx, car.mfaFlags[mfa_idx] != 0 ? 0 : 1);
}

// 0x00296f98 VCarMfaPage::OnBtnBackClicked
void VCarMfaPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarMfa);
}

// 0x00296b28 VCarMfaPage::OnBtnCurConClicked
void VCarMfaPage::OnBtnCurConClicked() { ToggleMfaOption(0, 0); }
// 0x00296b5c VCarMfaPage::OnBtnAvgConClicked
void VCarMfaPage::OnBtnAvgConClicked() { ToggleMfaOption(0, 1); }
void VCarMfaPage::OnBtnRefuelAmountClick() { ToggleMfaOption(0, 2); }
void VCarMfaPage::OnBtnConConClicked() { ToggleMfaOption(1, 10); }
void VCarMfaPage::OnBtnEcoTipsClicked() { ToggleMfaOption(1, 9); }
void VCarMfaPage::OnBtnTravelTimeClicked() { ToggleMfaOption(0, 3); }
void VCarMfaPage::OnBtnDisTravelClicked() { ToggleMfaOption(0, 4); }
void VCarMfaPage::OnBtnAvgSpeedcked() { ToggleMfaOption(0, 5); }
void VCarMfaPage::OnBtnDigSpeedClicked() { ToggleMfaOption(0, 6); }
void VCarMfaPage::OnBtnSpeedWarningClicked() { ToggleMfaOption(0, 7); }
void VCarMfaPage::OnBtnOilTempClicked() { ToggleMfaOption(0, 8); }

void VCarMfaPage::OnBtnRestStartClicked() {
    if (!CheckOperable(2)) return;
    ShowResetPopup(true, 1);
}

void VCarMfaPage::OnBtnResetLongClicked() {
    if (!CheckOperable(2)) return;
    ShowResetPopup(true, 2);
}

// 0x002971ac VCarMfaPage::OnBtnPopRestClicked
void VCarMfaPage::OnBtnPopRestClicked() {
    VBAPProxy::Instance()->OnSetBAPResetDriveData(m_reset_type == 1 ? 1 : 2);
    ShowResetPopup(false, 0);
}

void VCarMfaPage::OnBtnPopCancelClicked() {
    ShowResetPopup(false, 0);
}

void VCarMfaPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 3) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0x5e || sel == 0x5f) {
            UpdateViewOption();
            UpdateListDisplay();
        } else if (sel == 0x45 || sel == 0x46) {
            UpdateListInfo();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

// 0x00297220 hmi_car_mfa_event_handler
unsigned VCarMfaPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    VCarMfaPage* page = static_cast<VCarMfaPage*>(VPageManager::Instance()->FindPage(kScrCarMfa));
    if (key == 7 && page && !page->m_popup_shown) {
        page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(7) ? 1u : 0u;
    }
    if (key == 8 && page && !page->m_popup_shown) {
        page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(8) ? 1u : 0u;
    }
    if (key == 6 && page && !page->m_popup_shown) {
        page->RREPushHandler(state);
        return hmi_wrapper_igdt_release_key(6) ? 1u : 0u;
    }
    return 0;
}
