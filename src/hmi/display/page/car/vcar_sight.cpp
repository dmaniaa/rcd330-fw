// Stock source: display/page/car/vcar_sight.cpp
#include "display/page/car/vcar_sight.h"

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
#include "display/controls/controlbase/listelem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarSight = 0x18;

const uint32_t kAccentTags[12] = {
    0x421015a4, 0x421015a5, 0x421015a6, 0x421015a7,
    0x421015a8, 0x421015a9, 0x421015aa, 0x421015ab,
    0x421015ac, 0x42101443, 0x42101444, 0x42101445,
};

// 0x00287710 VCarSightPage::CreateScrollBar
Scrollbar* CreateSightScrollbar() {
    IgdtTextItem* const no_text = 0;
    IgdtButton* up = new IgdtButton(0x2d2, 0x44, 0x37, 0x37, 0x10003d1, 0, 0x10003d1, 0x10003d1, 0, no_text, 0, 0);
    IgdtButton* down = new IgdtButton(0x2d2, 0x19f, 0x37, 0x37, 0x10003d2, 0, 0x10003d2, 0x10003d2, 0, no_text, 0, 0);
    IgdtButton* knob = new IgdtButton(0x2d2, 0x75, 0x37, 0x37, 0x41000026, 0, 0x41000026, 0x10003d3, 0, no_text, 0, 0x41000026);
    ItemContainer parts;
    parts.push_back(new IgdtImageItem(0x2d2, 0x44, 0x37, 10, 0x421015ad, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x4e, 0x37, 0x17, 0x421015ae, 0));
    parts.push_back(new IgdtImageItem(0x2d2, 0x1cc, 0x37, 10, 0x421015af, 0));
    CompositeBackground* track = new CompositeBackground(0x2d2, 0x44, 0x37, 0x192, 0, 0, 2, parts, 0);
    track->SetSize(55, 402);
    IgdtButton* bg = new IgdtButton(0x2d2, 0x44, 0x37, 0x192, 0, 0, 0x40100ad4, 0, track, no_text, 0, 0);
    Slider* ind = new Slider(knob, knob->GetTouchId(), 0x2d2, 0x75, 0, 0xf9);
    return new Scrollbar(0x40100ad3, 0x40100ad3, up, down, ind, bg, 0, 100, 6);
}

void StyleToggle(VSelectButtonCtrl* btn, ItemBase* cursor, uint32_t text_id) {
    if (!btn) return;
    btn->SetCursor(cursor);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    btn->SetText(0, text_id);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x00287b2c VCarSightPage::VCarSightPage
VCarSightPage::VCarSightPage()
    : m_title(0), m_list(0), m_scrollbar(0) {
    for (int i = 0; i < 5; ++i) m_btns[i] = 0;

    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    m_title = new IgdtTextItem(0x25b);
    m_title->SetText(0xaa4du);
    AddChild(m_title);

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000391, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(btn_back);

    ControlCreator::CreateCompositeBackground(this, kScrCarSight, 0x40100a32, 0, 0x3d, 800, 0x0c, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarSight, 0x40100ad1, 0, 0x3f, 800, 0x1a2, 3);
    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarSight, 0x40100ad2, 0x16, 0x83, 0x2ad, 0x47, 3);
    if (cursor) cursor->SetVisibility(false);

    ItemContainer items;
    IgdtTextItem* hdr_mirrors_txt = new IgdtTextItem(0x254);
    IgdtButton* hdr_mirrors = new IgdtButton(0x16, 0x3f, 0x2ad, 0x47, 0x40100ab6, 0, 0, 0, 0, hdr_mirrors_txt, 0, 0x40100ab6);
    hdr_mirrors->SetText(0, 0xad72u);
    hdr_mirrors->SetState(2);
    items.push_back(new ListElem(hdr_mirrors, 10));

    m_btns[0] = ControlCreator::CreateSelectButton(kScrCarSight, 0x40100ab7, 0x16, 0x83, 0x2f6, 0x47, 1);
    StyleToggle(m_btns[0], cursor, 0xab72u);
    if (m_btns[0]) {
        connect(m_btns[0], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAdjustmentClicked()));
        items.push_back(m_btns[0]);
    }
    m_btns[1] = ControlCreator::CreateSelectButton(kScrCarSight, 0x40100abc, 0x16, 199, 0x2f6, 0x47, 1);
    StyleToggle(m_btns[1], cursor, 0xac6bu);
    if (m_btns[1]) {
        connect(m_btns[1], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnLoweringClicked()));
        items.push_back(m_btns[1]);
    }
    m_btns[2] = ControlCreator::CreateSelectButton(kScrCarSight, 0x40100ac1, 0x16, 0x10b, 0x2f6, 0x47, 1);
    StyleToggle(m_btns[2], cursor, 0xabe4u);
    if (m_btns[2]) {
        connect(m_btns[2], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnFoldInClicked()));
        items.push_back(m_btns[2]);
    }

    IgdtTextItem* hdr_wipers_txt = new IgdtTextItem(600);
    IgdtButton* hdr_wipers = new IgdtButton(0x16, 0x14f, 0x2ad, 0x47, 0x40100ac6, 0, 0, 0, 0, hdr_wipers_txt, 0, 0x40100ac6);
    hdr_wipers->SetText(0, 0xada1u);
    hdr_wipers->SetState(2);
    items.push_back(new ListElem(hdr_wipers, 10));

    m_btns[3] = ControlCreator::CreateSelectButton(kScrCarSight, 0x40100ac7, 0x16, 0x193, 0x2f6, 0x47, 1);
    StyleToggle(m_btns[3], cursor, 0xaceau);
    if (m_btns[3]) {
        connect(m_btns[3], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnAutomaticWipingClicked()));
        items.push_back(m_btns[3]);
    }
    m_btns[4] = ControlCreator::CreateSelectButton(kScrCarSight, 0x40100acc, 0x16, 0x1e9, 0x2f6, 0x47, 1);
    StyleToggle(m_btns[4], cursor, 0xaad6u);
    if (m_btns[4]) {
        connect(m_btns[4], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnRearWipingClicked()));
        items.push_back(m_btns[4]);
    }

    m_scrollbar = CreateSightScrollbar();
    AddChild(m_scrollbar);
    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, m_scrollbar, 0x40100ab5, 0x40100ad1, 0x44, -3);
    AddChild(m_list);
}

VCarSightPage::~VCarSightPage() {}

void VCarSightPage::Start() {
    VBasePage::Start();
    if (UpdateList()) UpdateListInfo();
}

void VCarSightPage::Resume() {
    VBasePage::Resume();
    if (UpdateList()) UpdateListInfo();
}

// 0x00287090 VCarSightPage::UpdateList
bool VCarSightPage::UpdateList() {
    if (!m_list) return false;
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_list->RestoreAllItems(false);

    const bool mirror_adapt = diag->AdaptationBit(0x21, 0);
    const bool mirror_fsg = car.fsg[0x0e].status != 0;
    const bool any_mirror_cfg = car.mirrorCfg[0] || car.mirrorCfg[1] || car.mirrorCfg[2];
    if (!mirror_adapt || !mirror_fsg || !any_mirror_cfg) {
        m_list->RemoveItem(0, false);
        m_list->RemoveItem(1, false);
        m_list->RemoveItem(2, false);
        m_list->RemoveItem(3, false);
    } else {
        if (!car.mirrorCfg[2]) m_list->RemoveItem(1, false); // sync
        if (!car.mirrorCfg[0]) m_list->RemoveItem(2, false); // lower
        if (!car.mirrorCfg[1]) m_list->RemoveItem(3, false); // fold
    }

    const bool wiper_adapt = diag->AdaptationBit(0x0c, 0);
    const bool rain_fsg = car.fsg[0x0d].status != 0;
    const bool rear_fsg = car.fsg[0x0c].status != 0;
    if (!wiper_adapt || (!rain_fsg && !rear_fsg)) {
        m_list->RemoveItem(4, false);
        m_list->RemoveItem(5, false);
        m_list->RemoveItem(6, false);
    } else {
        if (!rain_fsg) m_list->RemoveItem(5, false);
        if (!rear_fsg) m_list->RemoveItem(6, false);
    }

    m_list->UpdateList();
    if (m_list->GetDisplayedItemCount() < 7) {
        m_list->ScrollTo(0);
        m_list->UpdateList();
    }
    if (m_list->GetDisplayedItemCount() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarSight);
        return false;
    }
    return true;
}

// 0x00286b8c VCarSightPage::UpdateListInfo
void VCarSightPage::UpdateListInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_btns[0]) m_btns[0]->SetSelectIndex(car.mirrorSync != 0 ? 1 : 0);
    if (m_btns[1]) m_btns[1]->SetSelectIndex(car.mirrorLower != 0 ? 1 : 0);
    if (m_btns[2]) m_btns[2]->SetSelectIndex(car.mirrorFold != 0 ? 1 : 0);
    if (m_btns[3]) m_btns[3]->SetSelectIndex(car.autoWiper != 0 ? 1 : 0);
    if (m_btns[4]) m_btns[4]->SetSelectIndex(car.rearWiper != 0 ? 1 : 0);
    if (m_list) m_list->UpdateList();
}

bool VCarSightPage::CheckMirrorOperable() {
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.drivingLock && !diag->AdaptationBit(0x21, 2)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return false;
    }
    if (car.fsg[0x0e].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[0x0e].detail ? car.fsg[0x0e].detail : 0x14);
        return false;
    }
    return car.fsg[0x0e].status == 2;
}

bool VCarSightPage::CheckWiperOperable(unsigned fsg_id) {
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.drivingLock && !diag->AdaptationBit(0x0c, 2)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return false;
    }
    if (car.fsg[fsg_id].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[fsg_id].detail ? car.fsg[fsg_id].detail : 0x14);
        return false;
    }
    return car.fsg[fsg_id].status == 2;
}

void VCarSightPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarSight);
}

void VCarSightPage::OnBtnAdjustmentClicked() {
    if (!CheckMirrorOperable()) return;
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().mirrorSync;
    VBAPProxy::Instance()->OnSetBAPMirror(0, cur == 0 ? 1 : 0);
}

void VCarSightPage::OnBtnLoweringClicked() {
    if (!CheckMirrorOperable()) return;
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().mirrorLower;
    VBAPProxy::Instance()->OnSetBAPMirror(1, cur == 0 ? 1 : 0);
}

void VCarSightPage::OnBtnFoldInClicked() {
    if (!CheckMirrorOperable()) return;
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().mirrorFold;
    VBAPProxy::Instance()->OnSetBAPMirror(2, cur == 0 ? 1 : 0);
}

void VCarSightPage::OnBtnAutomaticWipingClicked() {
    if (!CheckWiperOperable(0x0d)) return;
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().autoWiper;
    VBAPProxy::Instance()->OnSetBAPAutoWiper(cur == 0 ? 1 : 0);
}

void VCarSightPage::OnBtnRearWipingClicked() {
    if (!CheckWiperOperable(0x0c)) return;
    const uint8_t cur = VBAPProxy::Instance()->GetCarStatus().rearWiper;
    VBAPProxy::Instance()->OnSetBAPAutoWiperReverse(cur == 0 ? 1 : 0);
}

void VCarSightPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarSight);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0x6e || sel == 0x70) {
            if (UpdateList()) UpdateListInfo();
        } else if (sel == 0x2c || sel == 0x2d || sel == 0x2e) {
            UpdateListInfo();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
