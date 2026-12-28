// Stock source: display/page/car/vcarpersonaleditmain.cpp
#include "display/page/car/vcarpersonaleditmain.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/phone/vphonedata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarPersonalEditMain = 0x13;

void StyleBtn(IgdtButton* btn, ItemBase* cursor, uint32_t text_id) {
    if (!btn) return;
    if (cursor) btn->SetCursor(cursor);
    if (text_id != 0) btn->SetText(0, text_id);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x0038f6b8 VCarPersonalEditMain::VCarPersonalEditMain
VCarPersonalEditMain::VCarPersonalEditMain()
    : m_list(0),
      m_title(0),
      m_header(0),
      m_btn_rename(0),
      m_btn_copy(0),
      m_btn_reset(0) {
    static const uint32_t kAccentTags[12] = {
        0x42101273, 0x42101274, 0x42101275, 0x42101276,
        0x42101277, 0x42101278, 0x42101279, 0x4210127a,
        0x4210127b, 0x42101285, 0x42101286, 0x42101287,
    };
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarPersonalEditMain, 0x4010093b, 0x16, 0x3f, 0x2f6, 0x44, 3);
    if (cursor) cursor->SetVisibility(false);
    ControlCreator::CreateCompositeBackground(this, kScrCarPersonalEditMain, 0x4010093a, 0, 0x3f, 800, 0x19b, 3);
    IgdtButton* btn_back = ControlCreator::CreateButton(this, kScrCarPersonalEditMain, 0x4010093c, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (btn_back) connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarPersonalEditMain, 0x40100942, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0x202);
    AddChild(m_title);
    m_header = new IgdtTextItem(0x16, 0x3f, 0x2f6, 0x47, 0x1fe, 0, 0, 0, 0, 0x45100238, 0x40100924, 0x40100924);
    m_header->SetText("", 0);

    m_btn_rename = ControlCreator::CreateButton(kScrCarPersonalEditMain, 0x40100925, 0x16, 0x83, 0x2f6, 0x47, 1);
    StyleBtn(m_btn_rename, cursor, 0x1deefu);
    if (m_btn_rename) connect(m_btn_rename, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnRenameClicked()));

    m_btn_copy = ControlCreator::CreateButton(kScrCarPersonalEditMain, 0x4010092c, 0x16, 199, 0x2f6, 0x47, 1);
    StyleBtn(m_btn_copy, cursor, 0x1de4bu);
    if (m_btn_copy) connect(m_btn_copy, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnCopyClicked()));

    m_btn_reset = ControlCreator::CreateButton(kScrCarPersonalEditMain, 0x40100933, 0x16, 0x10b, 0x2f6, 0x47, 1);
    StyleBtn(m_btn_reset, cursor, 0x1df37u);
    if (m_btn_reset) connect(m_btn_reset, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnResetClicked()));

    ItemContainer items;
    items.push_back(new ListElem(m_header, 10));
    if (m_btn_rename) items.push_back(m_btn_rename);
    if (m_btn_copy) items.push_back(m_btn_copy);
    if (m_btn_reset) items.push_back(m_btn_reset);
    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100923, 0x4010093a, 0x44, -3);
    AddChild(m_list);
    m_list->RemoveItem(0, false);
    UpdateData();
}

VCarPersonalEditMain::~VCarPersonalEditMain() {}

// 0x0038eb90 VCarPersonalEditMain::Start
void VCarPersonalEditMain::Start() {
    VBasePage::Start();
    if (m_list) m_list->UpdateList();
    UpdateData();
    if (m_btn_rename) {
        const uint8_t u = VBAPProxy::Instance()->GetCarStatus().persActiveUser;
        m_btn_rename->SetState(u == 4 ? 2 : 0);
    }
}

void VCarPersonalEditMain::Resume() {
    VBasePage::Resume();
    if (m_list) m_list->UpdateList();
    UpdateData();
    if (m_btn_rename) {
        const uint8_t u = VBAPProxy::Instance()->GetCarStatus().persActiveUser;
        m_btn_rename->SetState(u == 4 ? 2 : 0);
    }
}

// 0x0038ecdc VCarPersonalEditMain::UpdateData
void VCarPersonalEditMain::UpdateData() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const uint8_t u = car.persActiveUser;
    const int idx = (u >= 1 && u <= 4) ? (u - 1) : 0;
    static const uint32_t kDefaultTitle[4] = {0x1deb3, 0x1dec2, 0x1ded1, 0x1dee0};
    if (m_title) {
        if (u != 4 && car.persUsers[idx].len > 0 && car.persUsers[idx].name[0] != '\0') {
            m_title->SetText(car.persUsers[idx].name, 0);
        } else {
            m_title->SetText(kDefaultTitle[idx]);
        }
    }
    if (m_btn_rename) m_btn_rename->SetText(0, 0x1deefu);
    if (m_btn_copy) m_btn_copy->SetText(0, 0x1de4bu);
    if (m_btn_reset) m_btn_reset->SetText(0, 0x1df37u);
}

void VCarPersonalEditMain::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarPersonalEditMain);
}

// 0x0038f680 VCarPersonalEditMain::OnBtnRenameClicked
void VCarPersonalEditMain::OnBtnRenameClicked() {
    VPhoneData::Instance()->SetSpellerMode(1, 1);
    VDisplayProxy::Instance()->PushPage(0xf5);
}

void VCarPersonalEditMain::OnBtnCopyClicked() {
    VDisplayProxy::Instance()->PushPage(0x12);
}

// 0x0038f634 VCarPersonalEditMain::OnBtnResetClicked
void VCarPersonalEditMain::OnBtnResetClicked() {
    VBAPProxy::Instance()->SetPersAction(4);
    VDisplayProxy::Instance()->ShowPopPage(0xa6);
}

void VCarPersonalEditMain::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarPersonalEditMain);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        if (msg.data[0] == 0x99 || msg.data[0] == 0xa9) UpdateData();
    }
    VBasePage::OnReceiveMsg(msg);
}
