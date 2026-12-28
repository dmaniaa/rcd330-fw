// Stock source: display/page/car/vcar_openclose.cpp
#include "display/page/car/vcar_openclose.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/controls/controlbase/listelem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/car/vcar_mfa.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarOpenClose = 0x0f;

const uint32_t kAccentTags[30] = {
    0x42100fb3, 0x42100fb4, 0x42100fb5, 0x42100fb6, 0x42100fb7,
    0x42100fb8, 0x42100fb9, 0x42100fba, 0x42100fbb, 0x42100fc5,
    0x42100fc6, 0x42100fc7, 0x42100ffa, 0x42100ffb, 0x42100ffc,
    0x42100ffd, 0x42100ffe, 0x42100fff, 0x42101000, 0x42101001,
    0x42101002, 0x42101035, 0x42101036, 0x42101037, 0x42101038,
    0x42101039, 0x4210103a, 0x4210103b, 0x4210103c, 0x4210103d,
};

void StyleBtn(IgdtButton* btn, ItemBase* cursor, uint32_t text_id) {
    if (!btn) return;
    if (cursor) btn->SetCursor(cursor);
    if (text_id != 0) btn->SetText(0, text_id);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
    if (IgdtTextItem* sub = btn->GetTextItem(1)) {
        sub->SetGlowIds(0x42100670, 0x42100671, 0x42100672);
    }
}

} // namespace

// 0x0027d1a0 VCarOpenClosePage::VCarOpenClosePage
VCarOpenClosePage::VCarOpenClosePage()
    : m_static_list(0),
      m_scrollbar(0),
      m_btn_back(0),
      m_btn_window(0),
      m_btn_oc(0),
      m_btn_rain(0),
      m_btn_doors(0),
      m_btn_lock(0),
      m_btn_unlock(0),
      m_btn_easyopen(0),
      m_btn_bootcover(0),
      m_btn_asc(0),
      m_btn_ims(0),
      m_dropdown(0),
      m_dropdown_btn(0),
      m_dropdown_oc(0),
      m_dropdown_oc_btn(0) {
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x401007e5, 0, 0x3f, 800, 0x19b, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x40100761, 0, 0, 800, 0x1e0, 3);
    m_btn_back = ControlCreator::CreateButton(this, kScrCarOpenClose, 0x401007e7, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btn_back) connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x401007ed, 0, 0x3d, 800, 0x0c, 1);
    hmi_wrapper_igdt_set_text_id(0x1cf, 0xa9e3u);

    m_scrollbar = CreateCarMfaScrollbar();
    if (m_scrollbar) {
        connect(m_scrollbar, SIGNAL(SigScrollBarDisplayed(bool)), this, SLOT(OnScrollBarDisplayed(bool)));
        AddChild(m_scrollbar);
    }

    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x401007e6, 0x16, 0x3f, 0x2ad, 0x47, 3);
    CompositeBackground* dd_cursor1 = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x40100806, 0x16c, 0x3f, 0x154, 0x47, 3);
    CompositeBackground* dd_cursor2 = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x40100820, 0x16c, 0x3f, 0x154, 0x47, 3);
    if (cursor) cursor->SetVisibility(false);
    if (dd_cursor1) dd_cursor1->SetVisibility(false);
    if (dd_cursor2) dd_cursor2->SetVisibility(false);

    IgdtTextItem* hdr_win = new IgdtTextItem(0x16, 0x3f, 0x2ad, 0x47, 0x1c1, 0, 0, 0, 0, 0x451001fb, 0x401007b3, 0x401007b3);
    hdr_win->SetText(0x99adu);
    IgdtTextItem* hdr_door = new IgdtTextItem(0x16, 0x14f, 0x2ad, 0x47, 0x1c6, 0, 0, 0, 0, 0x45100200, 0x401007c4, 0x401007c4);
    hdr_door->SetText(0x9958u);

    m_btn_window = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007b4, 0x16, 0x83, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_window, cursor, 0x97b2u);
    if (m_btn_window) connect(m_btn_window, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnWindowClicked()));

    m_btn_oc = ControlCreator::CreateButton(kScrCarOpenClose, 0x401007b8, 0x16, 199, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_oc, cursor, 0x380u);
    if (m_btn_oc) connect(m_btn_oc, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnOpenComfortClicked()));

    m_btn_rain = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007c0, 0x16, 0x10b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_rain, cursor, 0x552u);
    if (m_btn_rain) connect(m_btn_rain, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAutoRainCloseClicked()));

    m_btn_doors = ControlCreator::CreateButton(kScrCarOpenClose, 0x401007c5, 0x16, 0x193, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_doors, cursor, 0x990au);
    if (m_btn_doors) connect(m_btn_doors, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDoorsClicked()));

    m_btn_lock = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007cd, 0x16, 0x1d7, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_lock, cursor, 0x96d6u);
    if (m_btn_lock) connect(m_btn_lock, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnLockClicked()));

    m_btn_unlock = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007d1, 0x16, 0x21b, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_unlock, cursor, 0x9740u);
    if (m_btn_unlock) connect(m_btn_unlock, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnUnlockClicked()));

    m_btn_easyopen = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007d5, 0x16, 0x25f, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_easyopen, cursor, 0x1dbebu);
    if (m_btn_easyopen) connect(m_btn_easyopen, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnEasyOpenClicked()));

    m_btn_bootcover = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007d9, 0x16, 0x2a3, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_bootcover, cursor, 0x44eu);
    if (m_btn_bootcover) connect(m_btn_bootcover, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBootCoverClicked()));

    m_btn_asc = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007dd, 0x16, 0x2e7, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_asc, cursor, 0x983bu);
    if (m_btn_asc) connect(m_btn_asc, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnASCClicked()));

    m_btn_ims = ControlCreator::CreateSelectButton(kScrCarOpenClose, 0x401007e1, 0x16, 0x329, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_ims, cursor, 0x989fu);
    if (m_btn_ims) connect(m_btn_ims, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnIMSClicked()));

    ItemContainer items;
    items.push_back(new ListElem(hdr_win, 10));
    if (m_btn_window) items.push_back(m_btn_window);
    if (m_btn_oc) items.push_back(m_btn_oc);
    if (m_btn_rain) items.push_back(m_btn_rain);
    items.push_back(new ListElem(hdr_door, 10));
    if (m_btn_doors) items.push_back(m_btn_doors);
    if (m_btn_lock) items.push_back(m_btn_lock);
    if (m_btn_unlock) items.push_back(m_btn_unlock);
    if (m_btn_easyopen) items.push_back(m_btn_easyopen);
    if (m_btn_bootcover) items.push_back(m_btn_bootcover);
    if (m_btn_asc) items.push_back(m_btn_asc);
    if (m_btn_ims) items.push_back(m_btn_ims);

    m_static_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x401007b2, 0x401007e5, 0x44, -3);
    AddChild(m_static_list);

    // Door unlocking dropdown (All doors / Single door / Vehicle side)
    CompositeBackground* sep1a = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x40100800, 0x177, 0x84, 0x13e, 2, 1);
    CompositeBackground* sep1b = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x40100805, 0x177, 200, 0x13e, 2, 1);
    static const uint32_t kDoorTags[3] = {0x401007f8, 0x401007fc, 0x40100801};
    static const uint32_t kDoorText[3] = {0x9630, 0x9651, 0x9699};
    static const char* const kDoorSlots[3] = {
        SLOT(OnDropDownBtn1Clicked()), SLOT(OnDropDownBtn2Clicked()), SLOT(OnDropDownBtn3Clicked()),
    };
    ItemContainer dd1;
    for (int i = 0; i < 3; ++i) {
        VSelectButtonCtrl* b = ControlCreator::CreateSelectButton(kScrCarOpenClose, kDoorTags[i], 0x16c, 0x3f + i * 0x44, 0x154, 0x47, 0);
        if (b) {
            if (i == 1) b->SetDivider(sep1a);
            if (i == 2) b->SetDivider(sep1b);
            StyleBtn(b, dd_cursor1, kDoorText[i]);
            connect(b, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kDoorSlots[i]);
            dd1.push_back(b);
        }
    }
    StaticList* dd1_list = new StaticList(0x16c, 0x3f, 0x178, 0x19b, dd1, 0, 0x401007f6, 0, 0x44, -3);
    CompositeBackground* dd1_bg = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x401007f7, 0x154, 0x28, 0x184, 0xfe, 3);
    m_dropdown_btn = ControlCreator::CreateButton(this, kScrCarOpenClose, 0x401007ef, 0x16, 0x193, 0x2ad, 0x47, 1);
    StyleBtn(m_dropdown_btn, 0, 0x990au);
    if (m_dropdown_btn) connect(m_dropdown_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDoorsClicked()));
    m_dropdown = new VDropdownCtrl(3, dd1_list, 0x10002ab, 0x10002ac, dd1_bg, m_dropdown_btn);
    m_dropdown->ShowDropDown(false, 0, true);
    AddChild(m_dropdown);

    // Convenience opening dropdown (All windows / Driver window / Off)
    CompositeBackground* sep2a = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x4010081a, 0x177, 0x84, 0x13e, 2, 1);
    CompositeBackground* sep2b = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x4010081f, 0x177, 200, 0x13e, 2, 1);
    static const uint32_t kOcTags[3] = {0x40100812, 0x40100816, 0x4010081b};
    static const uint32_t kOcText[3] = {0x421, 0x430, 0x43f};
    static const char* const kOcSlots[3] = {
        SLOT(OnDropDownOCBtn1Clicked()), SLOT(OnDropDownOCBtn2Clicked()), SLOT(OnDropDownOCBtn3Clicked()),
    };
    ItemContainer dd2;
    for (int i = 0; i < 3; ++i) {
        VSelectButtonCtrl* b = ControlCreator::CreateSelectButton(kScrCarOpenClose, kOcTags[i], 0x16c, 0x3f + i * 0x44, 0x154, 0x47, 0);
        if (b) {
            if (i == 1) b->SetDivider(sep2a);
            if (i == 2) b->SetDivider(sep2b);
            StyleBtn(b, dd_cursor2, kOcText[i]);
            connect(b, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kOcSlots[i]);
            dd2.push_back(b);
        }
    }
    StaticList* dd2_list = new StaticList(0x16c, 0x3f, 0x178, 0x19b, dd2, 0, 0x40100810, 0, 0x44, -3);
    CompositeBackground* dd2_bg = ControlCreator::CreateCompositeBackground(this, kScrCarOpenClose, 0x40100811, 0x154, 0x28, 0x184, 0xfe, 3);
    m_dropdown_oc_btn = ControlCreator::CreateButton(this, kScrCarOpenClose, 0x40100808, 0x16, 199, 0x2ad, 0x47, 1);
    StyleBtn(m_dropdown_oc_btn, 0, 0x380u);
    if (m_dropdown_oc_btn) connect(m_dropdown_oc_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnOpenComfortClicked()));
    m_dropdown_oc = new VDropdownCtrl(3, dd2_list, 0x10002b5, 0x10002b6, dd2_bg, m_dropdown_oc_btn);
    m_dropdown_oc->ShowDropDown(false, 0, true);
    AddChild(m_dropdown_oc);
}

VCarOpenClosePage::~VCarOpenClosePage() {}

// 0x0027b154 VCarOpenClosePage::Start
void VCarOpenClosePage::Start() {
    VBasePage::Start();
    SetListView();
    UpdateListInfo();
    UpdateDoorDropdown();
    UpdateComfortDropdown();
}

void VCarOpenClosePage::Resume() {
    VBasePage::Resume();
    SetListView();
    UpdateListInfo();
    UpdateDoorDropdown();
    UpdateComfortDropdown();
}

// 0x0027c4e8 VCarOpenClosePage::OnScrollBarDisplayed
void VCarOpenClosePage::OnScrollBarDisplayed(bool visible) {
    if (visible) {
        hmi_wrapper_igdt_set_x(0x401007cc, 0);
        hmi_wrapper_igdt_set_x(0x42100f61, 0x28c);
        hmi_wrapper_igdt_set_x(0x42100f62, 0x287);
        hmi_wrapper_igdt_set_x(0x42100f63, 0x28c);
        hmi_wrapper_igdt_set_x(0x45100202, 0x185);
        hmi_wrapper_igdt_set_x(0x401007f5, 0);
        if (m_btn_doors && m_btn_doors->GetTextItem(1)) m_btn_doors->GetTextItem(1)->SetX(0x185);
        hmi_wrapper_igdt_set_x(0x42100f4b, 0x16c);
        hmi_wrapper_igdt_set_x(0x42101010, 0x16c);
        hmi_wrapper_igdt_set_x(0x42100f48, 0x28c);
        hmi_wrapper_igdt_set_x(0x42100f49, 0x287);
        hmi_wrapper_igdt_set_x(0x4210100d, 0x28c);
        hmi_wrapper_igdt_set_x(0x4210100e, 0x287);
        if (m_dropdown_oc) m_dropdown_oc->SetDropDownType(0);
        if (m_btn_oc && m_btn_oc->GetTextItem(1)) m_btn_oc->GetTextItem(1)->SetX(0x185);
        if (m_dropdown_oc_btn && m_dropdown_oc_btn->GetTextItem(1)) m_dropdown_oc_btn->GetTextItem(1)->SetX(0x185);
        if (m_dropdown_btn && m_dropdown_btn->GetTextItem(1)) m_dropdown_btn->GetTextItem(1)->SetX(0x185);
        if (m_dropdown) m_dropdown->SetDropDownType(0);
    } else {
        hmi_wrapper_igdt_set_x(0x401007cc, 0x25);
        hmi_wrapper_igdt_set_x(0x42100f61, 0x2d5);
        hmi_wrapper_igdt_set_x(0x42100f62, 0x2d0);
        hmi_wrapper_igdt_set_x(0x42100f63, 0x2d5);
        hmi_wrapper_igdt_set_x(0x401007f5, 0x25);
        hmi_wrapper_igdt_set_x(0x42100f4b, 0x191);
        hmi_wrapper_igdt_set_x(0x42101010, 0x191);
        hmi_wrapper_igdt_set_x(0x42100f48, 0x2d5);
        hmi_wrapper_igdt_set_x(0x42100f49, 0x2d0);
        hmi_wrapper_igdt_set_x(0x4210100d, 0x2d5);
        hmi_wrapper_igdt_set_x(0x4210100e, 0x2d0);
        if (m_btn_doors && m_btn_doors->GetTextItem(1)) m_btn_doors->GetTextItem(1)->SetX(0x1aa);
        if (m_dropdown_oc) m_dropdown_oc->SetDropDownType(1);
        if (m_btn_oc && m_btn_oc->GetTextItem(1)) m_btn_oc->GetTextItem(1)->SetX(0x1aa);
        if (m_dropdown_oc_btn && m_dropdown_oc_btn->GetTextItem(1)) m_dropdown_oc_btn->GetTextItem(1)->SetX(0x1aa);
        if (m_dropdown_btn && m_dropdown_btn->GetTextItem(1)) m_dropdown_btn->GetTextItem(1)->SetX(0x1aa);
        if (m_dropdown) m_dropdown->SetDropDownType(1);
    }
}

// 0x0027b548 VCarOpenClosePage::SetListView
void VCarOpenClosePage::SetListView() {
    if (!m_static_list) return;
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();

    const bool win_adapt = diag->AdaptationBit(0x07, 0);
    const bool f0f = car.fsg[0x0f].status != 0;
    const bool f53 = car.fsg[0x53].status != 0;
    const bool f54 = car.fsg[0x54].status != 0;
    if (!win_adapt) {
        for (int i = 0; i < 4; ++i) m_static_list->RemoveItem(i, false);
    } else {
        if (f0f) m_static_list->RestoreItem(1, false);
        else m_static_list->RemoveItem(1, false);
        if (f53 && region != 0) m_static_list->RestoreItem(2, false);
        else {
            m_static_list->RemoveItem(2, false);
            if (m_dropdown_oc && m_dropdown_oc->IsVisible()) m_dropdown_oc->ShowDropDown(false, 0, true);
        }
        if (f54 && region != 0) m_static_list->RestoreItem(3, false);
        else m_static_list->RemoveItem(3, false);
        const bool any_win = (region == 0) ? f0f : (f0f || f53 || f54);
        if (any_win) m_static_list->RestoreItem(0, false);
        else m_static_list->RemoveItem(0, false);
    }

    const bool door_adapt = diag->AdaptationBit(0x0f, 0);
    if (!door_adapt) {
        for (int i = 4; i < 12; ++i) m_static_list->RemoveItem(i, false);
    } else {
        const bool any_unlock_valid = car.doorUnlockValid[0] || car.doorUnlockValid[1] || car.doorUnlockValid[2];
        const bool show5 = car.fsg[0x14].status != 0 && any_unlock_valid;
        const bool show6 = car.fsg[0x13].status != 0;
        const bool show7 = car.fsg[0x12].status != 0;
        const bool show8 = region != 0 && car.fsg[0x52].status != 0;
        const bool show9 = region != 0 && car.fsg[0x83].status != 0;
        const bool show10 = car.fsg[0x11].status != 0;
        const bool show11 = car.fsg[0x10].status != 0;
        if (show5) m_static_list->RestoreItem(5, false); else m_static_list->RemoveItem(5, false);
        if (show6) m_static_list->RestoreItem(6, false); else m_static_list->RemoveItem(6, false);
        if (show7) m_static_list->RestoreItem(7, false); else m_static_list->RemoveItem(7, false);
        if (show8) m_static_list->RestoreItem(8, false); else m_static_list->RemoveItem(8, false);
        if (show9) m_static_list->RestoreItem(9, false); else m_static_list->RemoveItem(9, false);
        if (show10) m_static_list->RestoreItem(10, false); else m_static_list->RemoveItem(10, false);
        if (show11) m_static_list->RestoreItem(11, false); else m_static_list->RemoveItem(11, false);
        const bool any_door = show5 || show6 || show7 || show8 || show9 || show10 || show11;
        if (any_door) m_static_list->RestoreItem(4, false); else m_static_list->RemoveItem(4, false);
    }

    if (m_static_list->GetDisplayedItemCount() < 7) {
        m_static_list->ScrollTo(0);
    }
    m_static_list->UpdateList();
    OnScrollBarDisplayed(m_static_list->GetDisplayedItemCount() > 6);
    if (m_static_list->GetDisplayedItemCount() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarOpenClose);
    }
}

// 0x0027bf40 VCarOpenClosePage::UpdateListInfo
void VCarOpenClosePage::UpdateListInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_btn_window) m_btn_window->SetSelectIndex(car.winAutoClose != 0 ? 1 : 0);
    if (m_btn_lock) m_btn_lock->SetSelectIndex(car.autoLock != 0 ? 1 : 0);
    if (m_btn_unlock) {
        m_btn_unlock->SetState(car.autoLock == 0 ? 2 : 0);
        m_btn_unlock->SetSelectIndex(car.autoUnlock != 0 ? 1 : 0);
    }
    if (m_btn_asc) m_btn_asc->SetSelectIndex(car.alarmSystem != 0 ? 1 : 0);
    if (m_btn_ims) m_btn_ims->SetSelectIndex(car.intMonitor != 0 ? 1 : 0);
    if (m_btn_rain) m_btn_rain->SetSelectIndex(car.winRainClose != 0 ? 1 : 0);
    if (m_btn_easyopen) m_btn_easyopen->SetSelectIndex(car.easyOpen != 0 ? 1 : 0);
    if (m_btn_bootcover) m_btn_bootcover->SetSelectIndex(car.bootCover != 0 ? 1 : 0);
}

// 0x0027bcdc VCarOpenClosePage::UpdateDoorDropdown
void VCarOpenClosePage::UpdateDoorDropdown() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_dropdown) {
        m_dropdown->ShowItem(1, car.doorUnlockValid[0]);
        m_dropdown->ShowItem(2, car.doorUnlockValid[1]);
        m_dropdown->ShowItem(0, car.doorUnlockValid[2]);
    }
    uint32_t lbl = 0x9630u;
    int active = 0;
    if (car.doorUnlockMode == 1) {
        lbl = 0x9699u;
        active = 2;
    } else if (car.doorUnlockMode == 0) {
        lbl = 0x9651u;
        active = 1;
    } else {
        lbl = 0x9630u;
        active = 0;
    }
    if (m_dropdown) m_dropdown->SetActive(active);
    if (m_btn_doors) m_btn_doors->SetText(1, lbl);
    if (m_dropdown_btn) m_dropdown_btn->SetText(1, lbl);
}

// 0x0027bc00 VCarOpenClosePage::UpdateComfortDropdown
void VCarOpenClosePage::UpdateComfortDropdown() {
    const uint8_t mode = VBAPProxy::Instance()->GetCarStatus().winComfort;
    uint32_t lbl = 0x43fu;
    int active = 2;
    if (mode == 2) {
        lbl = 0x421u;
        active = 0;
    } else if (mode == 1) {
        lbl = 0x430u;
        active = 1;
    }
    if (m_dropdown_oc) m_dropdown_oc->SetActive(active);
    if (m_btn_oc) m_btn_oc->SetText(1, lbl);
    if (m_dropdown_oc_btn) m_dropdown_oc_btn->SetText(1, lbl);
}

bool VCarOpenClosePage::CheckOperable(unsigned fsg_id, unsigned adapt_idx) {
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

void VCarOpenClosePage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarOpenClose);
}

void VCarOpenClosePage::OnBtnWindowClicked() {
    if (!CheckOperable(0x0f, 0x07)) return;
    VBAPProxy::Instance()->OnSetBAPWdwAutoClose(VBAPProxy::Instance()->GetCarStatus().winAutoClose == 0 ? 1 : 0);
}

// 0x0027cdb0 VCarOpenClosePage::OnBtnOpenComfortClicked
void VCarOpenClosePage::OnBtnOpenComfortClicked() {
    if (!CheckOperable(0x53, 0x07)) return;
    if (!m_dropdown_oc) return;
    if (!m_dropdown_oc->IsVisible()) {
        if (m_static_list) m_static_list->ClearCursor();
        int idx = m_static_list ? m_static_list->GetDisplayedIndex(m_btn_oc) : 0;
        m_dropdown_oc->ShowDropDown(true, idx >= 0 ? idx : 0, true);
    } else {
        m_dropdown_oc->ShowDropDown(false, 0, true);
    }
}

void VCarOpenClosePage::OnBtnAutoRainCloseClicked() {
    if (!CheckOperable(0x54, 0x07)) return;
    VBAPProxy::Instance()->OnSetBAPAutoRainClose(VBAPProxy::Instance()->GetCarStatus().winRainClose == 0 ? 1 : 0);
}

// 0x0027cca0 VCarOpenClosePage::OnBtnDoorsClicked
void VCarOpenClosePage::OnBtnDoorsClicked() {
    if (!CheckOperable(0x14, 0x0f)) return;
    if (!m_dropdown) return;
    if (!m_dropdown->IsVisible()) {
        if (m_static_list) m_static_list->ClearCursor();
        UpdateDoorDropdown();
        int idx = m_static_list ? m_static_list->GetDisplayedIndex(m_btn_doors) : 0;
        m_dropdown->ShowDropDown(true, idx >= 0 ? idx : 0, true);
    } else {
        m_dropdown->ShowDropDown(false, 0, true);
    }
}

// 0x0027b33c VCarOpenClosePage::OnBtnLockClicked
void VCarOpenClosePage::OnBtnLockClicked() {
    if (!CheckOperable(0x13, 0x0f)) return;
    VBAPProxy::Instance()->OnSetBAPAutoLock(VBAPProxy::Instance()->GetCarStatus().autoLock == 0 ? 2 : 0);
}

// 0x0027cf00 VCarOpenClosePage::OnBtnUnlockClicked
void VCarOpenClosePage::OnBtnUnlockClicked() {
    if (!CheckOperable(0x12, 0x0f)) return;
    VBAPProxy::Instance()->OnSetBAPAutoUnlock(VBAPProxy::Instance()->GetCarStatus().autoUnlock == 0 ? 1 : 0);
}

// 0x0027cf24 VCarOpenClosePage::OnBtnEasyOpenClicked
void VCarOpenClosePage::OnBtnEasyOpenClicked() {
    if (!CheckOperable(0x52, 0x0f)) return;
    VBAPProxy::Instance()->OnSetBAPEasyOpen(VBAPProxy::Instance()->GetCarStatus().easyOpen == 0 ? 1 : 0);
}

// 0x0027cf48 VCarOpenClosePage::OnBtnBootCoverClicked
void VCarOpenClosePage::OnBtnBootCoverClicked() {
    if (!CheckOperable(0x83, 0x0f)) return;
    VBAPProxy::Instance()->OnSetBAPBootCover(VBAPProxy::Instance()->GetCarStatus().bootCover == 0 ? 1 : 0);
}

// 0x0027cf6c VCarOpenClosePage::OnBtnASCClicked
void VCarOpenClosePage::OnBtnASCClicked() {
    if (!CheckOperable(0x11, 0x0f)) return;
    VBAPProxy::Instance()->OnSetBAPAlarmSystem(VBAPProxy::Instance()->GetCarStatus().alarmSystem == 0 ? 1 : 0);
}

// 0x0027cf90 VCarOpenClosePage::OnBtnIMSClicked
void VCarOpenClosePage::OnBtnIMSClicked() {
    if (!CheckOperable(0x10, 0x0f)) return;
    VBAPProxy::Instance()->OnSetBAPIntMonitorSystem(VBAPProxy::Instance()->GetCarStatus().intMonitor == 0 ? 1 : 0);
}

// 0x0027d008 VCarOpenClosePage::OnDropDownBtn1Clicked
void VCarOpenClosePage::OnDropDownBtn1Clicked() {
    if (m_dropdown) m_dropdown->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPDoorOpen(0, 2);
}

// 0x0027d030 VCarOpenClosePage::OnDropDownBtn2Clicked
void VCarOpenClosePage::OnDropDownBtn2Clicked() {
    if (m_dropdown) m_dropdown->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPDoorOpen(0, 0);
}

// 0x0027d058 VCarOpenClosePage::OnDropDownBtn3Clicked
void VCarOpenClosePage::OnDropDownBtn3Clicked() {
    if (m_dropdown) m_dropdown->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPDoorOpen(0, 1);
}

// 0x0027cfb4 VCarOpenClosePage::OnDropDownOCBtn1Clicked
void VCarOpenClosePage::OnDropDownOCBtn1Clicked() {
    if (m_dropdown_oc) m_dropdown_oc->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPOpenComfort(2);
}

// 0x0027cfd0 VCarOpenClosePage::OnDropDownOCBtn2Clicked
void VCarOpenClosePage::OnDropDownOCBtn2Clicked() {
    if (m_dropdown_oc) m_dropdown_oc->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPOpenComfort(1);
}

// 0x0027cfec VCarOpenClosePage::OnDropDownOCBtn3Clicked
void VCarOpenClosePage::OnDropDownOCBtn3Clicked() {
    if (m_dropdown_oc) m_dropdown_oc->ShowDropDown(false, 0, true);
    VBAPProxy::Instance()->OnSetBAPOpenComfort(0);
}

// 0x0027c160 VCarOpenClosePage::ReceiveMsg
void VCarOpenClosePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarOpenClose);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0xac || sel == 0x70) {
            SetListView();
            UpdateDoorDropdown();
        } else if (sel == 0x20) {
            UpdateDoorDropdown();
        } else if (sel == 0x78) {
            UpdateComfortDropdown();
        } else if (sel == 0x1f || sel == 0x21 || sel == 0x22 || sel == 0x23 || sel == 0x24 ||
                   sel == 0x77 || sel == 0x79 || sel == 0xa8) {
            UpdateListInfo();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
