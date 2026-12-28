// Stock source: display/page/car/vcar_climate.cpp
#include "display/page/car/vcar_climate.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarClimate = 0x08;

const uint32_t kAccentTags[12] = {
    0x42100653, 0x42100654, 0x42100655, 0x42100656,
    0x42100657, 0x42100658, 0x42100659, 0x4210065a,
    0x4210065b, 0x4210065d, 0x4210065e, 0x4210065f,
};

uint32_t ClimateAccentColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x002a3050 VCarClimatePage::VCarClimatePage
VCarClimatePage::VCarClimatePage()
    : m_list(0), m_title(0), m_backBtn(0), m_autoBtn(0),
      m_notOperable(false), m_reason(6), m_autoOn(0) {
    const uint32_t accent = ClimateAccentColor();
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    ControlCreator::CreateComposite(this, kScrCarClimate, 0x40100372, 0, 0x3d, 800, 0xc, 1);

    m_title = new IgdtTextItem(0x8f);
    m_title->SetText(0x2e72u);
    AddChild(m_title);

    IgdtTextItem* const no_text = 0;
    m_backBtn = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x40100373, 0x1000108, 0, no_text, 0, 0);
    connect(m_backBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(m_backBtn);

    ControlCreator::CreateComposite(this, kScrCarClimate, 0x40100370, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor = ControlCreator::CreateComposite(kScrCarClimate, 0x40100371, 0x16, 0x83, 0x2f6, 0x47, 3);
    if (cursor) AddChild(cursor);

    IgdtTextItem* hdrText = new IgdtTextItem(0x8d);
    IgdtButton* header = new IgdtButton(0x16, 0x3f, 0x2f6, 0x47, 0x4010036a, 0, 0, 0, 0, hdrText, 0, 0x4010036a);
    header->SetText(0, 0x2f80u);
    header->SetState(2);

    m_autoBtn = ControlCreator::CreateSelectButton(kScrCarClimate, 0x4010036b, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (m_autoBtn) {
        m_autoBtn->SetCursor(cursor);
        m_autoBtn->SetText(0, 0x2f15u);
        m_autoBtn->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = m_autoBtn->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_autoBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnAutoClicked()));
    }

    ItemContainer items;
    items.push_back(header);
    items.push_back(m_autoBtn);
    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100369, 0x40100370, 0x44, -3);
    AddChild(m_list);
}

// 0x002a29c8 VCarClimatePage::~VCarClimatePage
VCarClimatePage::~VCarClimatePage() {}

// 0x002a2a54 VCarClimatePage::OnBtnBackClicked
void VCarClimatePage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarClimate);
}

// 0x002a2a68 VCarClimatePage::UpdateClimateAutoOnoff
void VCarClimatePage::UpdateClimateAutoOnoff() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_autoOn = car.climSwHeaterAuto ? 1 : 0;
    m_notOperable = (car.fsg[0x3a].status != 2);
    m_reason = car.fsg[0x3a].detail;
    if (m_autoBtn) {
        m_autoBtn->SetSelectIndex(m_autoOn ? 1 : 0);
    }
}

// 0x002a2bb8 VCarClimatePage::CheckClimateOperable
bool VCarClimatePage::CheckClimateOperable() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(8, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return false;
    }
    if (!diag->AdaptationBit(8, 2) && car.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return false;
    }
    return true;
}

// 0x002a2c30 VCarClimatePage::OnBtnAutoClicked
void VCarClimatePage::OnBtnAutoClicked() {
    if (!CheckClimateOperable()) {
        if (m_autoBtn) m_autoBtn->SetSelectIndex(m_autoOn ? 1 : 0);
        return;
    }
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_autoOn = car.climSwHeaterAuto ? 1 : 0;
    if (m_notOperable) {
        if (m_autoBtn) m_autoBtn->SetSelectIndex(m_autoOn ? 1 : 0);
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(m_reason);
        return;
    }
    VBAPProxy::Instance()->OnSetBAPSteelWheelHeaterAutoOnOff(m_autoOn ? 0 : 1);
}

void VCarClimatePage::Start() {
    VBasePage::Start();
    UpdateClimateAutoOnoff();
}

void VCarClimatePage::Resume() {
    VBasePage::Resume();
    UpdateClimateAutoOnoff();
}

void VCarClimatePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        if (msg.data[0] == 0x0a || msg.data[0] == 0x2b || msg.data[0] == 0x40) {
            UpdateClimateAutoOnoff();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

// 0x002a2904 VCarClimatePage::IgdtKeyHandler
unsigned VCarClimatePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    VBasePage* page = VPageManager::Instance()->FindPage(kScrCarClimate);
    if (key == 7) {
        if (page) page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(7) ? 1u : 0u;
    }
    if (key == 8) {
        if (page) page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(8) ? 1u : 0u;
    }
    if (key == 6) {
        if (page) page->RREPushHandler(ev->code & 0x0f);
        return hmi_wrapper_igdt_release_key(6) ? 1u : 0u;
    }
    return 0;
}
