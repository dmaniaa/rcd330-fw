// Stock source: display/page/car/vcar_factorysetuppage.cpp
#include "display/page/car/vcar_factorysetuppage.h"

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
#include "display/controls/controlbase/listelem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarFactory = 0x0b;

const uint32_t kAccentTags[12] = {
    0x42100bb0, 0x42100bb1, 0x42100bb2, 0x42100bb3,
    0x42100bb4, 0x42100bb5, 0x42100bb6, 0x42100bb7,
    0x42100bb8, 0x42100bbc, 0x42100bbd, 0x42100bbe,
};

// 0x002a04fc VCarFactorySetupPage::CreateScrollBar
Scrollbar* CreateFactoryScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x10001cc, 0, 0x10001cc, 0x10001cc, 0, no_text, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x10001cd, 0, 0x10001cd, 0x10001cd, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x41000023, 0, 0x41000023, 0x10001ce, 0, no_text, 0, 0x41000023);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x42100bb9, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x42100bba, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x42100bbb, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    track->SetSize(55, 402);
    IgdtButton* bg = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100575, 0, track, no_text, 0, 0);
    Slider* ind = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100574, 0x40100574, up, down, ind, bg, 0, 100, 6);
}

void StyleButton(IgdtButton* btn, ItemBase* cursor) {
    if (!btn) return;
    if (cursor) btn->SetCursor(cursor);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

IgdtButton* MakeFactoryBtn(uint32_t tag, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t text_id, ItemBase* cursor) {
    IgdtButton* btn = ControlCreator::CreateButton(kScrCarFactory, tag, x, y, w, h, 1);
    if (!btn) return 0;
    if (!btn->GetTextItemCount()) btn->AddTextItem(new IgdtTextItem(text_id));
    StyleButton(btn, cursor);
    return btn;
}

} // namespace

// 0x002a0908 VCarFactorySetupPage::VCarFactorySetupPage
VCarFactorySetupPage::VCarFactorySetupPage()
    : m_list(0),
      m_scrollbar(0),
      m_title(0),
      m_btn_back(0),
      m_popup_bg(0),
      m_popup_line(0),
      m_btn_cancel(0),
      m_btn_restore(0),
      m_pending_row(-1),
      m_popup_shown(false) {
    for (int i = 0; i < 13; ++i) {
        m_row_btns[i] = 0;
        m_row_visible[i] = false;
    }
    for (int i = 0; i < 3; ++i) m_pop_lines[i] = 0;

    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarFactory, 0x40100578, 0, 0, 800, 0x1e0, 3);
    m_popup_bg = ControlCreator::CreateCompositeBackground(this, kScrCarFactory, 0x40100579, 0, 0, 800, 0x10c, 3);
    m_popup_line = ControlCreator::CreateCompositeBackground(this, kScrCarFactory, 0x4010057a, 0x4e, 0x8c, 0x283, 3, 0);
    m_btn_cancel = MakeFactoryBtn(0x4010057b, 0x47, 0x89, 0x149, 0x45, 0x11b, 0);
    m_btn_restore = MakeFactoryBtn(0x40100581, 400, 0x89, 0x149, 0x45, 0x11c, 0);
    if (m_btn_cancel) {
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnCancelClicked()));
        AddChild(m_btn_cancel);
    }
    if (m_btn_restore) {
        connect(m_btn_restore, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRestoreClicked()));
        AddChild(m_btn_restore);
    }
    for (int i = 0; i < 3; ++i) {
        m_pop_lines[i] = new IgdtTextItem(0x118 + static_cast<unsigned>(i));
        m_pop_lines[i]->SetText("", 0);
        AddChild(m_pop_lines[i]);
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarFactory, 0x40100576, 0, 0x3d, 800, 0x0c, 1);
    m_title = new IgdtTextItem(0x117);
    AddChild(m_title);
    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10001cf, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateCompositeBackground(this, kScrCarFactory, 0x40100572, 0, 0x3f, 800, 0x19b, 3);
    m_scrollbar = CreateFactoryScrollbar();
    AddChild(m_scrollbar);
    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarFactory, 0x40100573, 0x16, 0x83, 0x2ad, 0x47, 3);
    if (cursor) cursor->SetVisibility(false);

    IgdtTextItem* hdr_all = new IgdtTextItem(0x16, 0x3f, 0x2ad, 0x47, 0x10a, 0, 0, 0, 0, 0x45100144, 0x4010052e, 0x4010052e);
    hdr_all->SetText(0xa1c3u);
    AddChild(hdr_all);
    IgdtTextItem* hdr_ind = new IgdtTextItem(0x16, 199, 0x2ad, 0x47, 0x10c, 0, 0, 0, 0, 0x45100146, 0x40100535, 0x40100535);
    hdr_ind->SetText(0xa24cu);
    AddChild(hdr_ind);

    struct RowSpec { int idx; uint32_t tag; int y; uint32_t text_id; const char* slot; };
    static const RowSpec kRows[11] = {
        {1,  0x4010052f, 0x83,  0x10b, SLOT(OnBtnSetallClicked())},
        {3,  0x40100536, 0x10b, 0x10d, SLOT(OnDrivingClicked())},
        {4,  0x4010053c, 0x14f, 0x10e, SLOT(OnBtnParkClicked())},
        {5,  0x40100542, 0x193, 0x10f, SLOT(OnBtnLightClicked())},
        {6,  0x40100548, 0x1d7, 0x110, SLOT(OnAmbianceClicked())},
        {7,  0x4010054e, 0x21b, 0x111, SLOT(OnBtnSightClicked())},
        {8,  0x40100554, 0x25f, 0x112, SLOT(OnSeatsClicked())},
        {9,  0x4010055a, 0x2a3, 0x113, SLOT(OnBtnOpenAndCloseClicked())},
        {10, 0x40100560, 0x2e7, 0x114, SLOT(OnBtnMfaClicked())},
        {11, 0x40100566, 0x32b, 0x115, SLOT(OnBtnClimaClicked())},
        {12, 0x4010056c, 0x36f, 0x116, SLOT(OnPersonalizationClicked())},
    };
    ItemContainer items;
    items.push_back(new ListElem(hdr_all, 10));
    for (int k = 0; k < 11; ++k) {
        if (k == 1) items.push_back(new ListElem(hdr_ind, 10));
        IgdtButton* btn = MakeFactoryBtn(kRows[k].tag, 0x16, kRows[k].y, 0x2ad, 0x47, kRows[k].text_id, cursor);
        if (btn) {
            connect(btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kRows[k].slot);
            m_row_btns[kRows[k].idx] = btn;
            items.push_back(btn);
        }
    }
    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x4010052d, 0x40100572, 0x44, -3);
    AddChild(m_list);
}

VCarFactorySetupPage::~VCarFactorySetupPage() {}

void VCarFactorySetupPage::Start() {
    VBasePage::Start();
    UpdateData();
    SetListView();
}

void VCarFactorySetupPage::Resume() {
    VBasePage::Resume();
    UpdateData();
    SetListView();
}

// 0x0029d1f4 VCarFactorySetupPage::UpdateData
void VCarFactorySetupPage::UpdateData() {
    hmi_wrapper_igdt_set_branch(0x10001d0, 0);
    m_popup_shown = false;
    if (m_title) m_title->SetText(0xa550u);
    if (m_row_btns[1]) m_row_btns[1]->SetText(0, 0xa2bau);
    if (m_row_btns[3]) m_row_btns[3]->SetText(0, 0xa30cu);
    if (m_row_btns[4]) m_row_btns[4]->SetText(0, 0xa3ceu);
    if (m_row_btns[5]) m_row_btns[5]->SetText(0, 0xa3ddu);
    if (m_row_btns[6]) m_row_btns[6]->SetText(0, "Ambiance Light");
    if (m_row_btns[7]) m_row_btns[7]->SetText(0, 0xa3feu);
    if (m_row_btns[8]) m_row_btns[8]->SetText(0, 0xa4ddu);
    if (m_row_btns[9]) m_row_btns[9]->SetText(0, 0xa477u);
    if (m_row_btns[10]) m_row_btns[10]->SetText(0, 0xa501u);
    if (m_row_btns[11]) m_row_btns[11]->SetText(0, 0xa374u);
    if (m_row_btns[12]) m_row_btns[12]->SetText(0, 0xa383u);
    if (m_btn_cancel) m_btn_cancel->SetText(0, 0xa1a5u);
    if (m_btn_restore) m_btn_restore->SetText(0, 0xa1b4u);
}

// 0x0029dadc VCarFactorySetupPage::SetListView
void VCarFactorySetupPage::SetListView() {
    if (!m_list) return;
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const int region = VAppConnectProxy::Instance()->GetRegionMode();

    bool vis[13] = {};
    vis[0] = true;
    vis[1] = true;
    vis[2] = true;
    vis[3] = (region != 0) &&
             (diag->AdaptationBit(0x00, 0) || diag->AdaptationBit(0x03, 0) ||
              diag->AdaptationBit(0x05, 0) || diag->AdaptationBit(0x04, 0) ||
              diag->AdaptationBit(0x1c, 0) || diag->AdaptationBit(0x23, 0) ||
              diag->AdaptationBit(0x2f, 0));
    vis[4] = diag->AdaptationBit(0x02, 0);
    vis[5] = diag->AdaptationBit(0x01, 0) || (region != 0 && diag->AdaptationBit(0x06, 0));
    vis[6] = false; // Stock 0x29dadc unconditionally hides row 6 (Ambiance Light).
    vis[7] = diag->AdaptationBit(0x21, 0) || diag->AdaptationBit(0x0c, 0);
    vis[8] = (region != 0) && diag->AdaptationBit(0x0e, 0);
    vis[9] = diag->AdaptationBit(0x07, 0) || diag->AdaptationBit(0x0f, 0);
    vis[10] = diag->AdaptationBit(0x0a, 0);
    vis[11] = diag->AdaptationBit(0x08, 0) && car.climatronicMode == 0;
    vis[12] = (region != 0) && diag->AdaptationBit(0x0f, 0) && car.persActive;

    int visible_count = 0;
    for (int i = 0; i < 13; ++i) {
        m_row_visible[i] = vis[i];
        if (vis[i]) {
            m_list->RestoreItem(i, false);
            ++visible_count;
        } else {
            m_list->RemoveItem(i, false);
        }
    }
    if (visible_count < 4) {
        VDisplayProxy::Instance()->RemovePage(kScrCarFactory);
        return;
    }
    m_list->UpdateList();
}

// 0x0029e8f8 VCarFactorySetupPage::ShowConfirmPopup
void VCarFactorySetupPage::ShowConfirmPopup(int row_idx, uint32_t title_id, uint32_t item_id) {
    m_pending_row = row_idx;
    m_popup_shown = true;
    if (m_pop_lines[0]) m_pop_lines[0]->SetText(title_id);
    if (item_id == 0x18f92u) {
        if (m_pop_lines[1]) m_pop_lines[1]->SetText(0x18f92u);
        if (m_pop_lines[2]) m_pop_lines[2]->SetText("", 0);
        if (m_popup_bg) m_popup_bg->SetSize(800, 0xe4);
        if (m_popup_line) m_popup_line->SetRelY(100);
        if (m_btn_cancel) m_btn_cancel->SetRelY(0x61);
        if (m_btn_restore) m_btn_restore->SetRelY(0x61);
    } else if (VDisplayProxy::Instance()->GetLanguage() == 4) {
        if (m_pop_lines[1]) m_pop_lines[1]->SetText(0x18eb9u);
        hmi_wrapper_igdt_set_text_arg_ids(0x11a, 0x18efdu, item_id);
        if (m_popup_bg) m_popup_bg->SetSize(800, 0x10c);
        if (m_popup_line) m_popup_line->SetRelY(0x8c);
        if (m_btn_cancel) m_btn_cancel->SetRelY(0x89);
        if (m_btn_restore) m_btn_restore->SetRelY(0x89);
    } else {
        hmi_wrapper_igdt_set_text_arg_ids(0x119, 0x18eb9u, item_id);
        if (m_pop_lines[2]) m_pop_lines[2]->SetText("", 0);
        if (m_popup_bg) m_popup_bg->SetSize(800, 0xe4);
        if (m_popup_line) m_popup_line->SetRelY(100);
        if (m_btn_cancel) m_btn_cancel->SetRelY(0x61);
        if (m_btn_restore) m_btn_restore->SetRelY(0x61);
    }
    hmi_wrapper_igdt_set_branch(0x10001d0, 1);
}

void VCarFactorySetupPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarFactory);
}

void VCarFactorySetupPage::OnBtnSetallClicked() { ShowConfirmPopup(1, 0x18f04u, 0x18f92u); }
void VCarFactorySetupPage::OnDrivingClicked() { ShowConfirmPopup(3, 0x18f04u, 0xa30cu); }
void VCarFactorySetupPage::OnBtnParkClicked() { ShowConfirmPopup(4, 0x18f04u, 0xa3ceu); }
void VCarFactorySetupPage::OnBtnLightClicked() { ShowConfirmPopup(5, 0x18f04u, 0xa3ddu); }
void VCarFactorySetupPage::OnAmbianceClicked() { ShowConfirmPopup(6, 0x18f04u, 0xa3ddu); }
void VCarFactorySetupPage::OnBtnSightClicked() { ShowConfirmPopup(7, 0x18f04u, 0xa3feu); }
void VCarFactorySetupPage::OnSeatsClicked() { ShowConfirmPopup(8, 0x18f04u, 0xa4ddu); }
void VCarFactorySetupPage::OnBtnOpenAndCloseClicked() { ShowConfirmPopup(9, 0x18f04u, 0xa477u); }
void VCarFactorySetupPage::OnBtnMfaClicked() { ShowConfirmPopup(10, 0x18f04u, 0xa501u); }
void VCarFactorySetupPage::OnBtnClimaClicked() { ShowConfirmPopup(11, 0x18f04u, 0xa374u); }
void VCarFactorySetupPage::OnPersonalizationClicked() { ShowConfirmPopup(12, 0x18f04u, 0xa383u); }

void VCarFactorySetupPage::OnCancelClicked() {
    hmi_wrapper_igdt_set_branch(0x10001d0, 0);
    m_popup_shown = false;
    m_pending_row = -1;
}

// 0x0029c66c VCarFactorySetupPage::OnRestoreClicked
void VCarFactorySetupPage::OnRestoreClicked() {
    VBAPProxy* bap = VBAPProxy::Instance();
    switch (m_pending_row) {
    case 1: {
        // Stock 0x29c66c order for "All settings": 4, 5, 7, 9, 10, 11, 3, 6, 8, 12.
        static const struct { int row; uint8_t sel; } kAllOrder[10] = {
            {4, 0x41}, {5, 0x42}, {7, 0x43}, {9, 0x44}, {10, 0x45},
            {11, 0x46}, {3, 0xa4}, {6, 0xa5}, {8, 0xa6}, {12, 0xa7},
        };
        for (int i = 0; i < 10; ++i) {
            if (m_row_visible[kAllOrder[i].row]) bap->OnSetBAPResetCategory(kAllOrder[i].sel);
        }
        break;
    }
    case 3:  bap->OnSetBAPResetCategory(0xa4); break;
    case 4:  bap->OnSetBAPResetCategory(0x41); break;
    case 5:  bap->OnSetBAPResetCategory(0x42); break;
    case 6:  bap->OnSetBAPResetCategory(0xa5); break;
    case 7:  bap->OnSetBAPResetCategory(0x43); break;
    case 8:  bap->OnSetBAPResetCategory(0xa6); break;
    case 9:  bap->OnSetBAPResetCategory(0x44); break;
    case 10: bap->OnSetBAPResetCategory(0x45); break;
    case 11: bap->OnSetBAPResetCategory(0x46); break;
    case 12: bap->OnSetBAPResetCategory(0xa7); break;
    default: break;
    }
    hmi_wrapper_igdt_set_branch(0x10001d0, 0);
    m_popup_shown = false;
    m_pending_row = -1;
}

// 0x0029e568 VCarFactorySetupPage::ReceiveMsg
void VCarFactorySetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower) {
        if (VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
            VDisplayProxy::Instance()->RemovePage(kScrCarFactory);
            return;
        }
    } else if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0x5b || sel == 0x70) {
            SetListView();
        }
    } else if (msg.type == kDisplayMsgBap && msg.grp == 0xa2 && msg.sub == 9 && msg.len >= 2 &&
               msg.data[0] == 5) {
        SetListView();
    } else if (msg.type == 14 && msg.grp == 1) {
        UpdateData();
    }
    VBasePage::OnReceiveMsg(msg);
}
