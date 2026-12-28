// Stock source: display/page/climate/vclimate_pureair.cpp
#include "display/page/climate/vclimate_pureair.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrPureAir = 0x1e;

uint32_t PureAirAccentColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x00369ad0 VClimatePureairPage::VClimatePureairPage
VClimatePureairPage::VClimatePureairPage()
    : m_txtHeadline(0), m_txtAirClean(0), m_btnBack(0), m_btnAirClean(0), m_carModel(0x10) {
    for (int i = 0; i < 26; ++i) m_vehicles[i] = 0;

    const uint32_t accent = PureAirAccentColor();
    hmi_wrapper_igdt_set_color(0x42101749, accent);
    hmi_wrapper_igdt_set_color(0x4210174a, accent);
    hmi_wrapper_igdt_set_color(0x4210174b, accent);

    ControlCreator::CreateComposite(this, kScrPureAir, 0x40100b73, 0, 0x3d, 800, 0xc, 1);

    m_btnBack = ControlCreator::CreateButton(kScrPureAir, 0x40100b67, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_btnBack) {
        connect(m_btnBack, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnBackClicked()));
        AddChild(m_btnBack);
    }

    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    m_txtHeadline = new IgdtTextItem(0x276);
    m_txtHeadline->SetText(region == 2 ? 0x1b0b9u : 0x1f6c0u);
    AddChild(m_txtHeadline);

    m_txtAirClean = new IgdtTextItem(0x278);
    if (region == 2) m_txtAirClean->SetText("");
    else m_txtAirClean->SetText(0x1b0f5u);
    AddChild(m_txtAirClean);

    m_btnAirClean = ControlCreator::CreateSelectButton(kScrPureAir, 0x40100b6d, 0x1d5, 1, 0xfa, 0x3d, 1);
    if (m_btnAirClean) {
        if (IgdtTextItem* t = m_btnAirClean->GetTextItem(0)) {
            t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        m_btnAirClean->SetVisibility(true);
        connect(m_btnAirClean, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnBtnAirCleanClicked()));
        AddChild(m_btnAirClean);
    }

    for (int i = 0; i < 26; ++i) {
        m_vehicles[i] = ControlCreator::CreateDynamicItem(this, kScrPureAir, 0x300062du + static_cast<uint32_t>(i));
    }
    m_carModel = VPowerProxy::Instance()->GetVehicleModel();
}

VClimatePureairPage::~VClimatePureairPage() {}

void VClimatePureairPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrPureAir);
}

// 0x00369978 VClimatePureairPage::OnBtnAirCleanClicked
void VClimatePureairPage::OnBtnAirCleanClicked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(8, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return;
    }
    if (!diag->AdaptationBit(8, 2) && car.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return;
    }
    VBAPProxy::Instance()->OnSetBAPAirClean(car.climPureAirProgress ? 0 : 1);
}

// 0x003695c4 VClimatePureairPage::UpdatePureInfo
void VClimatePureairPage::UpdatePureInfo() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    int model = m_carModel;
    if (model < 0 || model > 0x19 || model == 0x0b) model = 0x10;
    m_carModel = model;

    if (VDynamicItem* v = m_vehicles[model]) {
        v->SetDynIndex(car.climPureAirProgress ? static_cast<int>(car.climPureAirActive) - 2 : -1);
    }
    if (m_btnAirClean) {
        m_btnAirClean->SetSelectIndex(car.climPureAirProgress ? 1 : 0);
        m_btnAirClean->SetTextColor(0xffffffffu, 0x66666666u);
    }
    if (m_txtAirClean) {
        if (car.climPureAirActive == 0) {
            m_txtAirClean->SetText(0x1b002u);
            m_txtAirClean->SetVisibility(true);
        } else if (car.climPureAirActive >= 1 && car.climPureAirActive <= 10 &&
                   VAppConnectProxy::Instance()->GetRegionMode() != 2) {
            if (car.climPureAirProgress) m_txtAirClean->SetText(0x1b0f5u);
            else m_txtAirClean->SetText("");
        } else {
            m_txtAirClean->SetText("");
        }
    }
}

void VClimatePureairPage::Start() {
    VBasePage::Start();
    UpdatePureInfo();
}

void VClimatePureairPage::Resume() {
    VBasePage::Resume();
    UpdatePureInfo();
}

void VClimatePureairPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        if (msg.data[0] == 0x76 || msg.data[0] == 0x0a) {
            UpdatePureInfo();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}
