// Stock source: display/page/car/vcar_seat_setting.cpp
#include "display/page/car/vcar_seat_setting.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/controls/controlbase/listelem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarSeats = 0x15;

const uint32_t kAccentTags[12] = {
    0x42101434, 0x42101435, 0x42101436, 0x42101437,
    0x42101438, 0x42101439, 0x4210143a, 0x4210143b,
    0x4210143c, 0x4210143d, 0x4210143e, 0x4210143f,
};

void StyleToggle(VSelectButtonCtrl* btn, ItemBase* cursor, uint32_t text_id) {
    if (!btn) return;
    btn->SetCursor(cursor);
    btn->SetText(0, text_id);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x0035e6f4 vcar_seat_setting::vcar_seat_setting
VCarSeatSettingPage::VCarSeatSettingPage()
    : m_list(0),
      m_title(0),
      m_btn_back(0),
      m_btn_key(0),
      m_btn_left(0),
      m_btn_right(0) {
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarSeats, 0x40100a2f, 0, 0x3d, 800, 0x0c, 1);
    m_title = new IgdtTextItem(0x22c);
    m_title->SetText(0x1ae40u);
    AddChild(m_title);

    m_btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x40100a30, 0x1000390, 0, static_cast<IgdtTextItem*>(0), 0, 0);
    connect(m_btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_btn_back);

    ControlCreator::CreateCompositeBackground(this, kScrCarSeats, 0x40100a2d, 0, 0x3f, 800, 0x19b, 3);
    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarSeats, 0x40100a2e, 0x16, 0x83, 0x2f6, 0x47, 3);
    if (cursor) cursor->SetVisibility(false);

    IgdtTextItem* hdr_mem_txt = new IgdtTextItem(0x227);
    IgdtButton* hdr_mem = new IgdtButton(0x16, 0x3f, 0x2f6, 0x47, 0x40100a1c, 0, 0, 0, 0, hdr_mem_txt, 0, 0x40100a1c);
    hdr_mem->SetText(0, 0x1af30u);
    hdr_mem->SetState(2);

    m_btn_key = ControlCreator::CreateSelectButton(kScrCarSeats, 0x40100a1d, 0x16, 0x83, 0x2f6, 0x47, 1);
    StyleToggle(m_btn_key, cursor, 0x1adcdu);
    if (m_btn_key) connect(m_btn_key, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnCarKeyActiveClicked()));

    IgdtTextItem* hdr_easy = new IgdtTextItem(0x16, 199, 0x2f6, 0x47, 0x229, 0, 0, 0, 0, 0x45100263, 0x40100a22, 0x40100a22);
    hdr_easy->SetText(0x1ae9fu);

    m_btn_left = ControlCreator::CreateSelectButton(kScrCarSeats, 0x40100a23, 0x16, 0x10b, 0x2f6, 0x47, 1);
    StyleToggle(m_btn_left, cursor, 0x1ad86u);
    if (m_btn_left) connect(m_btn_left, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnCarLeftSeatClicked()));

    m_btn_right = ControlCreator::CreateSelectButton(kScrCarSeats, 0x40100a28, 0x16, 0x14f, 0x2f6, 0x47, 1);
    StyleToggle(m_btn_right, cursor, 0x1adaau);
    if (m_btn_right) connect(m_btn_right, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnCarRightSeatClicked()));

    ItemContainer items;
    items.push_back(hdr_mem);
    if (m_btn_key) items.push_back(m_btn_key);
    items.push_back(new ListElem(hdr_easy, 10));
    if (m_btn_left) items.push_back(m_btn_left);
    if (m_btn_right) items.push_back(m_btn_right);

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100a1b, 0x40100a2d, 0x44, -3);
    AddChild(m_list);
}

VCarSeatSettingPage::~VCarSeatSettingPage() {}

void VCarSeatSettingPage::Start() {
    VBasePage::Start();
    UpdateList();
    UpdateListInfo();
}

void VCarSeatSettingPage::Resume() {
    VBasePage::Resume();
    UpdateList();
    UpdateListInfo();
}

// 0x0035e264 vcar_seat_setting::UpdateList
void VCarSeatSettingPage::UpdateList() {
    if (!m_list) return;
    VDiagProxy* diag = VDiagProxy::Instance();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fsg[0x77].status != 0 && diag->AdaptationBit(0x0e, 0)) {
        m_list->RestoreItem(0, false);
        m_list->RestoreItem(1, false);
    } else {
        m_list->RemoveItem(0, false);
        m_list->RemoveItem(1, false);
    }
    if (car.fsg[0x64].status != 0 && diag->AdaptationBit(0x0e, 0)) {
        if (car.seatEasyCfg[0] || car.seatEasyCfg[1]) m_list->RestoreItem(2, false);
        else m_list->RemoveItem(2, false);
        if (car.seatEasyCfg[0]) m_list->RestoreItem(3, false);
        else m_list->RemoveItem(3, false);
        if (car.seatEasyCfg[1]) m_list->RestoreItem(4, false);
        else m_list->RemoveItem(4, false);
    } else {
        m_list->RemoveItem(2, false);
        m_list->RemoveItem(3, false);
        m_list->RemoveItem(4, false);
    }
    m_list->UpdateList();
    if (m_list->GetDisplayedItemCount() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarSeats);
    }
}

// 0x0035e420 vcar_seat_setting::UpdateListInfo
void VCarSeatSettingPage::UpdateListInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (m_btn_key) m_btn_key->SetSelectIndex(car.seatKeyActive != 0 ? 1 : 0);
    if (m_btn_left) m_btn_left->SetSelectIndex(car.seatEasyLeft != 0 ? 1 : 0);
    if (m_btn_right) m_btn_right->SetSelectIndex(car.seatEasyRight != 0 ? 1 : 0);
}

void VCarSeatSettingPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarSeats);
}

// 0x0035e678 vcar_seat_setting::OnBtnCarKeyActiveClicked
void VCarSeatSettingPage::OnBtnCarKeyActiveClicked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fsg[0x77].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[0x77].detail ? car.fsg[0x77].detail : 0x14);
        return;
    }
    if (car.fsg[0x77].status != 2) return;
    VBAPProxy::Instance()->OnSetBAPSeatKeyActive(car.seatKeyActive == 0 ? 1 : 0);
}

// 0x0035e178 vcar_seat_setting::OnBtnCarLeftSeatClicked
void VCarSeatSettingPage::OnBtnCarLeftSeatClicked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fsg[0x64].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[0x64].detail ? car.fsg[0x64].detail : 0x14);
        return;
    }
    if (car.fsg[0x64].status != 2) return;
    VBAPProxy::Instance()->OnSetBAPSeatEasyEntry(car.seatEasyLeft == 0 ? 1 : 0, car.seatEasyRight);
}

// 0x0035e6c0 vcar_seat_setting::OnBtnCarRightSeatClicked
void VCarSeatSettingPage::OnBtnCarRightSeatClicked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fsg[0x64].status == 1) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(car.fsg[0x64].detail ? car.fsg[0x64].detail : 0x14);
        return;
    }
    if (car.fsg[0x64].status != 2) return;
    VBAPProxy::Instance()->OnSetBAPSeatEasyEntry(car.seatEasyLeft, car.seatEasyRight == 0 ? 1 : 0);
}

void VCarSeatSettingPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarSeats);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0xb9 || sel == 0x70) {
            UpdateList();
        } else if (sel == 0x9c || sel == 0x89) {
            UpdateListInfo();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
