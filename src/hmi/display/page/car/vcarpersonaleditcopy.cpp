// Stock source: display/page/car/vcarpersonaleditcopy.cpp
#include "display/page/car/vcarpersonaleditcopy.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
const uint8_t kScrCarPersonalEditCopy = 0x12;
} // namespace

// 0x00391824 VCarPersonalEditCopy::VCarPersonalEditCopy
VCarPersonalEditCopy::VCarPersonalEditCopy()
    : m_list(0), m_title(0) {
    for (int i = 0; i < 4; ++i) m_btns[i] = 0;

    static const uint32_t kAccentTags[12] = {
        0x42101239, 0x4210123a, 0x4210123b, 0x4210123c,
        0x4210123d, 0x4210123e, 0x4210123f, 0x42101240,
        0x42101241, 0x4210124b, 0x4210124c, 0x4210124d,
    };
    uint32_t accent = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        accent = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    CompositeBackground* cursor = ControlCreator::CreateCompositeBackground(this, kScrCarPersonalEditCopy, 0x4010091a, 0x16, 0x3f, 0x2f6, 0x44, 3);
    if (cursor) cursor->SetVisibility(false);
    ControlCreator::CreateCompositeBackground(this, kScrCarPersonalEditCopy, 0x40100919, 0, 0x3f, 800, 0x19b, 3);
    IgdtButton* btn_back = ControlCreator::CreateButton(this, kScrCarPersonalEditCopy, 0x4010091b, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (btn_back) connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarPersonalEditCopy, 0x40100921, 0, 0x3d, 800, 0x0c, 1);

    m_title = new IgdtTextItem(0x1fd);
    m_title->SetText(0x1dd9eu);
    AddChild(m_title);

    static const uint32_t kTags[4] = {0x401008fd, 0x40100904, 0x4010090b, 0x40100912};
    static const char* const kSlots[4] = {
        SLOT(OnBtnCopyDriver1()), SLOT(OnBtnCopyDriver2()),
        SLOT(OnBtnCopyDriver3()), SLOT(OnBtnCopyDriver4()),
    };
    ItemContainer items;
    for (int i = 0; i < 4; ++i) {
        m_btns[i] = ControlCreator::CreateSelectButton(kScrCarPersonalEditCopy, kTags[i], 0x16, 0x3f + i * 0x44, 0x2f6, 0x47, 1);
        if (m_btns[i]) {
            m_btns[i]->SetCursor(cursor);
            m_btns[i]->SetTextColor(0xff1a1a1a, 0x66666666);
            if (IgdtTextItem* t = m_btns[i]->GetTextItem(0)) {
                t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
            connect(m_btns[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, kSlots[i]);
            items.push_back(m_btns[i]);
        }
    }
    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x401008fc, 0x40100919, 0x44, -3);
    AddChild(m_list);
}

VCarPersonalEditCopy::~VCarPersonalEditCopy() {}

void VCarPersonalEditCopy::Start() {
    VBasePage::Start();
    UpdateData();
}

void VCarPersonalEditCopy::Resume() {
    VBasePage::Resume();
    UpdateData();
}

// 0x00390480 VCarPersonalEditCopy::UpdateData
void VCarPersonalEditCopy::UpdateData() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    static const uint32_t kDefaultStr[4] = {0x1dd62, 0x1dd71, 0x1dd80, 0x1dd8f};
    for (int i = 0; i < 4; ++i) {
        if (!m_btns[i]) continue;
        if (i < 3 && car.persUsers[i].len > 0 && car.persUsers[i].name[0] != '\0') {
            m_btns[i]->SetText(0, car.persUsers[i].name);
        } else {
            m_btns[i]->SetText(0, kDefaultStr[i]);
        }
        const bool is_cur = (car.persActiveUser == static_cast<uint8_t>(i + 1)) ||
                            (i == 3 && (car.persActiveUser == 0 || car.persActiveUser > 4));
        m_btns[i]->SetState(car.persActiveUser == static_cast<uint8_t>(i + 1) ? 2 : 0);
        m_btns[i]->SetSelectIndex(is_cur ? 1 : 0);
    }
    if (m_list) m_list->UpdateList();
}

void VCarPersonalEditCopy::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarPersonalEditCopy);
}

void VCarPersonalEditCopy::CopyTo(uint8_t target) {
    VBAPProxy::Instance()->SetPersTargetUser(target);
    VBAPProxy::Instance()->SetPersAction(5);
    VDisplayProxy::Instance()->ShowPopPage(0xa6);
}

// 0x003917ec VCarPersonalEditCopy::OnBtnCopyDriver1
void VCarPersonalEditCopy::OnBtnCopyDriver1() { CopyTo(1); }
// 0x003917b4 VCarPersonalEditCopy::OnBtnCopyDriver2
void VCarPersonalEditCopy::OnBtnCopyDriver2() { CopyTo(2); }
// 0x0039177c VCarPersonalEditCopy::OnBtnCopyDriver3
void VCarPersonalEditCopy::OnBtnCopyDriver3() { CopyTo(3); }
// 0x00391744 VCarPersonalEditCopy::OnBtnCopyDriver4
void VCarPersonalEditCopy::OnBtnCopyDriver4() { CopyTo(4); }

void VCarPersonalEditCopy::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarPersonalEditCopy);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        if (msg.data[0] == 0x99 || msg.data[0] == 0xa9) UpdateData();
    }
    VBasePage::OnReceiveMsg(msg);
}
