// Stock source: display/page/car/vcarpersonalmain.cpp
#include "display/page/car/vcarpersonalmain.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/vwithassociatectrl.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/car/vcar_mfa.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarPersonalMain = 0x11;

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

// 0x0038c61c VCarPersonalMain::VCarPersonalMain
VCarPersonalMain::VCarPersonalMain()
    : m_list(0),
      m_scrollbar(0),
      m_title(0),
      m_btn_active(0),
      m_btn_key_assign(0),
      m_btn_assign_now(0),
      m_btn_reset_all(0),
      m_dd_assign(0),
      m_dd_btn(0) {
    for (int i = 0; i < 4; ++i) {
        m_btn_profiles[i] = 0;
        m_btn_edits[i] = 0;
    }

    m_scrollbar = CreateCarMfaScrollbar();
    if (m_scrollbar) AddChild(m_scrollbar);

    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarPersonalMain, 0x401008de, 0x16, 0x3f, 0x2ad, 0x44, 3);
    if (cursor) cursor->SetVisibility(false);
    ControlCreator::CreateCompositeBackground(this, kScrCarPersonalMain, 0x401008dd, 0, 0x3f, 800, 0x19b, 3);
    IgdtButton* btn_back = ControlCreator::CreateButton(this, kScrCarPersonalMain, 0x401008df, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (btn_back) connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarPersonalMain, 0x401008e5, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(500);
    m_title->SetText(0x1e290u);
    AddChild(m_title);

    IgdtTextItem* hdr_pers = new IgdtTextItem(0x16, 0x3f, 0x2ad, 0x47, 0x1e8, 0, 0, 0, 0, 0x45100222, 0x4010088f, 0x4010088f);
    hdr_pers->SetText(0x1e281u);
    IgdtTextItem* hdr_acct = new IgdtTextItem(0x16, 199, 0x2ad, 0x47, 0x1ea, 0, 0, 0, 0, 0x45100224, 0x40100895, 0x40100895);
    hdr_acct->SetText(0x1e03au);
    IgdtTextItem* hdr_set = new IgdtTextItem(0x16, 0x21b, 0x2ad, 0x47, 0x1ef, 0, 0, 0, 0, 0x45100229, 0x401008c6, 0x401008c6);
    hdr_set->SetText(0x1e252u);

    m_btn_active = ControlCreator::CreateSelectButton(kScrCarPersonalMain, 0x40100890, 0x16, 0x83, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_active, cursor, 0x1e272u);
    if (m_btn_active) connect(m_btn_active, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnSystemActiveClicked()));

    static const uint32_t kProfTags[4] = {0x40100897, 0x401008a3, 0x401008af, 0x401008bb};
    static const uint32_t kEditTags[4] = {0x4010089d, 0x401008a9, 0x401008b5, 0x401008c1};
    static const uint32_t kProfDefaultStr[4] = {0x5126, 0x514f, 0x5178, 0x51a1};
    static const char* const kProfSlots[4] = {
        SLOT(OnBtnProfile1Clicked()), SLOT(OnBtnProfile2Clicked()),
        SLOT(OnBtnProfile3Clicked()), SLOT(OnBtnProfile4Clicked()),
    };

    ItemContainer items;
    items.push_back(new ListElem(hdr_pers, 10));
    if (m_btn_active) items.push_back(m_btn_active);
    items.push_back(new ListElem(hdr_acct, 10));

    for (int i = 0; i < 4; ++i) {
        const int y = 0x10b + i * 0x44;
        m_btn_profiles[i] = ControlCreator::CreateSelectButton(kScrCarPersonalMain, kProfTags[i], 0x16, y, 0x24e, 0x47, 1);
        StyleBtn(m_btn_profiles[i], cursor, kProfDefaultStr[i]);
        if (m_btn_profiles[i]) connect(m_btn_profiles[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kProfSlots[i]);

        m_btn_edits[i] = ControlCreator::CreateButton(kScrCarPersonalMain, kEditTags[i], 0x264, y, 0x5f, 0x47, 1);
        if (m_btn_edits[i]) connect(m_btn_edits[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnDriver1Clicked()));

        static const uint32_t kRowMoveTags[4] = {0x40100896, 0x401008a2, 0x401008ae, 0x401008ba};
        VWithAssociateCtrl* row = new VWithAssociateCtrl(0x16, y, 0x2ad, 0x47, m_btn_profiles[i], m_btn_edits[i], kRowMoveTags[i]);
        row->SetCursor(cursor);
        items.push_back(row);
    }

    items.push_back(new ListElem(hdr_set, 10));

    m_btn_key_assign = ControlCreator::CreateButton(kScrCarPersonalMain, 0x401008c7, 0x16, 0x25f, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_key_assign, cursor, 0x1e0ceu);
    if (m_btn_key_assign) {
        connect(m_btn_key_assign, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnKeyAssigningClicked()));
        items.push_back(m_btn_key_assign);
    }
    m_btn_assign_now = ControlCreator::CreateButton(kScrCarPersonalMain, 0x401008cf, 0x16, 0x2a3, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_assign_now, cursor, 0x1e0fau);
    if (m_btn_assign_now) {
        connect(m_btn_assign_now, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAssigningNowClicked()));
        items.push_back(m_btn_assign_now);
    }
    m_btn_reset_all = ControlCreator::CreateButton(kScrCarPersonalMain, 0x401008d6, 0x16, 0x2e7, 0x2ad, 0x47, 1);
    StyleBtn(m_btn_reset_all, cursor, 0x1e10au);
    if (m_btn_reset_all) {
        connect(m_btn_reset_all, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnPersonalResetAllClicked()));
        items.push_back(m_btn_reset_all);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x4010088e, 0x401008dd, 0x44, -3);
    AddChild(m_list);

    CompositeBackground* dd_cursor = ControlCreator::CreateCompositeBackground(this, kScrCarPersonalMain, 0x401008fa, 0x16c, 0x3f, 0x154, 0x47, 3);
    if (dd_cursor) dd_cursor->SetVisibility(false);
    CompositeBackground* sep = ControlCreator::CreateCompositeBackground(this, kScrCarPersonalMain, 0x401008f9, 0x177, 0x84, 0x13e, 2, 1);
    VSelectButtonCtrl* dd1 = ControlCreator::CreateSelectButton(kScrCarPersonalMain, 0x401008f1, 0x16c, 0x3f, 0x154, 0x47, 0);
    VSelectButtonCtrl* dd2 = ControlCreator::CreateSelectButton(kScrCarPersonalMain, 0x401008f5, 0x16c, 0x83, 0x154, 0x47, 0);
    if (dd1) {
        StyleBtn(dd1, dd_cursor, 0x1e0aeu);
        connect(dd1, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAssigningItem1Clicked()));
    }
    if (dd2) {
        dd2->SetDivider(sep);
        StyleBtn(dd2, dd_cursor, 0x1e0e2u);
        connect(dd2, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAssigningItem2Clicked()));
    }
    ItemContainer dd_items;
    if (dd1) dd_items.push_back(dd1);
    if (dd2) dd_items.push_back(dd2);
    StaticList* dd_list = new StaticList(0x16c, 0x3f, 0x154, 0x19b, dd_items, 0, 0x401008ef, 0, 0x44, -3);
    CompositeBackground* dd_bg = ControlCreator::CreateCompositeBackground(this, kScrCarPersonalMain, 0x401008f0, 0x154, 0x28, 0x184, 0xba, 3);
    m_dd_btn = ControlCreator::CreateButton(this, kScrCarPersonalMain, 0x401008e7, 0x16, 0x25f, 0x2ad, 0x47, 1);
    StyleBtn(m_dd_btn, 0, 0x1e0ceu);
    if (m_dd_btn) connect(m_dd_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnKeyAssigningClicked()));
    m_dd_assign = new VDropdownCtrl(2, dd_list, 0x100031a, 0x100031b, dd_bg, m_dd_btn);
    m_dd_assign->ShowDropDown(false, 0, true);
    AddChild(m_dd_assign);
}

VCarPersonalMain::~VCarPersonalMain() {}

void VCarPersonalMain::Start() {
    VBasePage::Start();
    VBAPProxy::Instance()->OnReqCarVsPersonalizationLength();
    UpdateListDisplay();
    UpdateData();
}

void VCarPersonalMain::Resume() {
    VBasePage::Resume();
    UpdateListDisplay();
    UpdateData();
}

// 0x00389824 VCarPersonalMain::UpdateListDisplay
void VCarPersonalMain::UpdateListDisplay() {
    if (!m_list) return;
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (!diag->AdaptationBit(0x0f, 0)) {
        for (int i = 0; i < 11; ++i) m_list->RemoveItem(i, false);
    } else {
        const bool f74 = car.fsg[0x74].status != 0;
        const bool f85 = car.fsg[0x85].status != 0;
        if (f74) {
            m_list->RestoreItem(0, false);
            m_list->RestoreItem(1, false);
            m_list->RestoreItem(8, false);
        } else {
            m_list->RemoveItem(0, false);
            m_list->RemoveItem(1, false);
            m_list->RemoveItem(8, false);
        }
        if (f85 && car.persSystemActive != 0) {
            for (int i = 2; i <= 7; ++i) m_list->RestoreItem(i, false);
            m_list->RestoreItem(9, false);
            m_list->RestoreItem(10, false);
        } else {
            for (int i = 2; i <= 7; ++i) m_list->RemoveItem(i, false);
            m_list->RemoveItem(9, false);
            m_list->RemoveItem(10, false);
        }
    }
    m_list->UpdateList();
    if (m_list->GetDisplayedItemCount() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarPersonalMain);
    }
}

// 0x0038a004 VCarPersonalMain::UpdateData
void VCarPersonalMain::UpdateData() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_btn_active) m_btn_active->SetSelectIndex(car.persSystemActive != 0 ? 1 : 0);

    static const uint32_t kDefaultStr[4] = {0x5126, 0x514f, 0x5178, 0x51a1};
    for (int i = 0; i < 4; ++i) {
        if (m_btn_profiles[i]) {
            if (i < 3 && car.persUsers[i].len > 0 && car.persUsers[i].name[0] != '\0') {
                m_btn_profiles[i]->SetText(0, car.persUsers[i].name);
            } else {
                m_btn_profiles[i]->SetText(0, kDefaultStr[i]);
            }
            m_btn_profiles[i]->SetSelectIndex(-1);
        }
        if (m_btn_edits[i]) m_btn_edits[i]->SetState(2);
    }
    if (car.persSystemActive == 0) {
        for (int i = 0; i < 4; ++i) {
            if (m_btn_profiles[i]) m_btn_profiles[i]->SetState(2);
        }
        if (m_btn_key_assign) m_btn_key_assign->SetState(2);
        if (m_btn_assign_now) m_btn_assign_now->SetState(2);
        if (m_btn_reset_all) m_btn_reset_all->SetState(2);
    } else {
        if (car.persActiveUser >= 1 && car.persActiveUser <= 4) {
            const int idx = car.persActiveUser - 1;
            if (m_btn_profiles[idx]) m_btn_profiles[idx]->SetSelectIndex(0);
            if (m_btn_edits[idx]) m_btn_edits[idx]->SetState(0);
        } else if (car.persActiveUser == 0x10) {
            if (m_btn_profiles[3]) m_btn_profiles[3]->SetSelectIndex(0);
        }
        for (int i = 0; i < 4; ++i) {
            if (m_btn_profiles[i]) m_btn_profiles[i]->SetState(0);
        }
        if (m_btn_key_assign) m_btn_key_assign->SetState(0);
        if (m_btn_assign_now) m_btn_assign_now->SetState(0);
        if (m_btn_reset_all) m_btn_reset_all->SetState(0);
    }
    UpdateKeyAssigningDD();
}

// 0x00389e2c VCarPersonalMain::UpdateKeyAssigningDD
void VCarPersonalMain::UpdateKeyAssigningDD() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const uint32_t lbl = car.persKeyAssign != 0 ? 0x1e0aeu : 0x1e0e2u;
    if (m_btn_key_assign) m_btn_key_assign->SetText(1, lbl);
    if (m_dd_btn) m_dd_btn->SetText(1, lbl);
    if (m_dd_assign) m_dd_assign->SetActive(car.persKeyAssign != 0 ? 0 : 1);
}

bool VCarPersonalMain::CheckOperable(unsigned fsg_id) {
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.drivingLock && !diag->AdaptationBit(0x0f, 2)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return false;
    }
    if (fsg_id < 0x91) {
        if (car.fsg[fsg_id].status == 1) {
            VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[fsg_id].detail ? car.fsg[fsg_id].detail : 0x14);
            return false;
        }
        if (car.fsg[fsg_id].status != 2) return false;
    }
    return true;
}

void VCarPersonalMain::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarPersonalMain);
}

// 0x0038c454 VCarPersonalMain::OnBtnSystemActiveClicked
void VCarPersonalMain::OnBtnSystemActiveClicked() {
    if (!CheckOperable(0x74)) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.persSystemActive == 0) {
        VBAPProxy::Instance()->OnSetBAPPersonalStatus(1, car.persKeyAssign);
    } else {
        VDisplayProxy::Instance()->ShowPopPage(0xaf);
    }
}

void VCarPersonalMain::SelectProfile(uint8_t profile_id) {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.persActiveUser == profile_id || !CheckOperable(0x85)) return;
    VBAPProxy::Instance()->SetPersTargetUser(profile_id);
    VBAPProxy::Instance()->SetPersAction(car.persCfg[1] ? 3 : 2);
    VDisplayProxy::Instance()->ShowPopPage(0xa6);
}

// 0x0038c344 VCarPersonalMain::OnBtnProfile1Clicked
void VCarPersonalMain::OnBtnProfile1Clicked() { SelectProfile(1); }
// 0x0038c234 VCarPersonalMain::OnBtnProfile2Clicked
void VCarPersonalMain::OnBtnProfile2Clicked() { SelectProfile(2); }
// 0x0038c11c VCarPersonalMain::OnBtnProfile3Clicked
void VCarPersonalMain::OnBtnProfile3Clicked() { SelectProfile(3); }
// 0x0038c00c VCarPersonalMain::OnBtnProfile4Clicked
void VCarPersonalMain::OnBtnProfile4Clicked() { SelectProfile(4); }

void VCarPersonalMain::OnBtnDriver1Clicked() {
    if (!CheckOperable(0x85)) return;
    VDisplayProxy::Instance()->PushPage(0x13);
}

void VCarPersonalMain::OnBtnKeyAssigningClicked() {
    if (!CheckOperable(0x74) || !m_dd_assign) return;
    if (!m_dd_assign->IsVisible()) {
        if (m_list) m_list->ClearCursor();
        int idx = m_list ? m_list->GetDisplayedIndex(m_btn_key_assign) : 0;
        m_dd_assign->ShowDropDown(true, idx >= 0 ? idx : 0, true);
    } else {
        m_dd_assign->ShowDropDown(false, 0, true);
    }
}

// 0x00389bf4 VCarPersonalMain::OnBtnAssigningItem1Clicked
void VCarPersonalMain::OnBtnAssigningItem1Clicked() {
    if (m_btn_key_assign) m_btn_key_assign->SetText(1, 0x1e0aeu);
    if (m_dd_assign) m_dd_assign->ShowDropDown(false, 0, true);
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->OnSetBAPPersonalStatus(car.persSystemActive, 1);
}

// 0x00389d10 VCarPersonalMain::OnBtnAssigningItem2Clicked
void VCarPersonalMain::OnBtnAssigningItem2Clicked() {
    if (m_btn_key_assign) m_btn_key_assign->SetText(1, 0x1e0e2u);
    if (m_dd_assign) m_dd_assign->ShowDropDown(false, 0, true);
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->OnSetBAPPersonalStatus(car.persSystemActive, 0);
}

// 0x0038bfc4 VCarPersonalMain::OnBtnAssigningNowClicked
void VCarPersonalMain::OnBtnAssigningNowClicked() {
    if (!CheckOperable(0xff)) return;
    VDisplayProxy::Instance()->ShowPopPage(0xad);
}

// 0x0038bf94 VCarPersonalMain::OnBtnPersonalResetAllClicked
void VCarPersonalMain::OnBtnPersonalResetAllClicked() {
    if (!CheckOperable(0xff)) return;
    VBAPProxy::Instance()->SetPersAction(1);
    VDisplayProxy::Instance()->ShowPopPage(0xa6);
}

// 0x0038b658 VCarPersonalMain::ReceiveMsg
void VCarPersonalMain::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarPersonalMain);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0x70 || sel == 0xaa) {
            UpdateListDisplay();
            UpdateData();
        } else if (sel == 0x99 || sel == 0xa9 || sel == 0xb7) {
            UpdateData();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
