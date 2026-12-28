// Stock source: display/page/car/vcar_ops.cpp
#include "display/page/car/vcar_ops.h"

#include <string.h>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrCarOps = 0x1a;

void ApplyOpsThemeColor() {
    uint32_t col = 0xffe6be00u;
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        col = (VPowerProxy::Instance()->GetPlatformType() == 1) ? 0xffd88000u : 0xff1e5affu;
    }
    hmi_wrapper_igdt_set_color(0x42101603, col);
    hmi_wrapper_igdt_set_color(0x42101604, col);
    hmi_wrapper_igdt_set_color(0x42101605, col);
    hmi_wrapper_igdt_set_color(0x421015f5, col);
}

// 0x00062d80 StretchThreeSliceBar
void StretchThreeSliceBar(const OpsRect& r, uint32_t leftTag, uint32_t midTag, uint32_t rightTag, int baseMidW) {
    hmi_wrapper_igdt_set_xy(leftTag, r.x, r.y);
    hmi_wrapper_igdt_set_xy(rightTag, static_cast<int16_t>(r.x + r.w - 10), r.y);
    hmi_wrapper_igdt_set_xy(midTag, static_cast<int16_t>(r.x + 10), r.y);
    hmi_wrapper_igdt_set_scale(leftTag, 1.0f, 1.0f);
    hmi_wrapper_igdt_set_scale(rightTag, 1.0f, 1.0f);
    const float sx = (baseMidW > 0) ? (static_cast<float>(static_cast<uint16_t>(r.w)) - 20.0f) / static_cast<float>(baseMidW) : 1.0f;
    hmi_wrapper_igdt_set_scale(midTag, sx, 1.0f);
}

// Maps distance byte to discrete step index (0..maxSteps-1), or -1 if out of range.
int DistanceToStep(uint8_t dist, int maxSteps) {
    if (dist < 0x10) return 0;
    const int step = 1 + static_cast<int>(dist - 0x10) / 0x0f;
    return (step < maxSteps) ? step : -1;
}

int MapSensorStatus(uint8_t stat) {
    const uint8_t idx = static_cast<uint8_t>(stat - 1);
    return (idx < 15) ? kOpsSensorStatusMap[idx] : 0;
}

bool HasSideFault(const uint8_t* s) {
    for (int i = 0; i < 4; ++i) {
        if (s[i] == 0x0f || s[i] == 0x0d) return true;
    }
    return false;
}

bool HasSideDefect(const uint8_t* s) {
    for (int i = 0; i < 4; ++i) {
        if (s[i] == 0x0f) return true;
    }
    return false;
}

bool HasSideBlocked(const uint8_t* s) {
    for (int i = 0; i < 4; ++i) {
        if (s[i] == 0x0d) return true;
    }
    return false;
}

} // namespace

// 0x001430dc VCarOpsPage::IgdtKeyHandler
unsigned VCarOpsPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t state = static_cast<uint8_t>(ev->code & 0x0f);
    const bool release = (state == 4 || state == 6 || state == 8 || state == 10);
    if (release && (key == 1 || key == 2 || key == 4 || key == 5 || key == 10)) {
        VBAPProxy::Instance()->CloseOpsPopup();
    } else if (release && key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2) {
        VBAPProxy::Instance()->CloseOpsPopup();
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00148ef0 VCarOpsPage::vcar_ops
VCarOpsPage::VCarOpsPage()
    : m_vehicle_type(1),
      m_cancel_btn(0),
      m_rvc_btn(0),
      m_brake_btn(0),
      m_mute_btn(0) {
    memset(m_dist, 0xff, sizeof(m_dist));
    memset(m_stat, 0xff, sizeof(m_stat));
    ApplyOpsThemeColor();

    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100afb, 0, 0x3d, 800, 0xc, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100af4, 0, 0x1a4, 800, 0x3c, 1);

    m_cancel_btn = ControlCreator::CreateButton(kScrCarOps, 0x40100af5, 0x2cf, 1, 0x3d, 0x3d, 1);
    if (m_cancel_btn) {
        connect(m_cancel_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnCancelButton()));
        AddChild(m_cancel_btn);
    }

    CompositeBackground* muteBg = ControlCreator::CreateCompositeBackground(kScrCarOps, 0x40100af3, 0x10, 0x167, 0x54, 0x40, 3);
    const uint32_t muteStatus[4] = {0x30005d3, 0x30005d4, 0x30005d5, 0};
    m_mute_btn = new VSelectButtonCtrl(0x10, 0x167, 0x54, 0x40, 0x40100af1, 0x10003e0, 0x40100af2, 0x10003e1,
                                       muteBg, static_cast<IgdtTextItem*>(0), 0, 0, muteStatus, 0);
    connect(m_mute_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnMuteButton()));
    AddChild(m_mute_btn);
    SetMuteButtonByBapViewoptionStatus();

    m_rvc_btn = ControlCreator::CreateButton(kScrCarOps, 0x40100aed, 0x10, 0x46, 0x54, 0x40, 3);
    if (m_rvc_btn) {
        connect(m_rvc_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OniRvcBtnButton()));
        AddChild(m_rvc_btn);
        if (VPowerProxy::Instance()->GetRvcCoded() == 0) {
            m_rvc_btn->SetVisibility(false);
        } else {
            const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
            const bool canSwitch = (st.carInfoFlag59d == 1 && st.carInfoFlag59c == 0);
            m_rvc_btn->SetState(canSwitch ? ButtonBase::STATE_NORMAL : ButtonBase::STATE_DISABLED);
            m_rvc_btn->SetVisibility(true);
        }
    }

    m_brake_btn = ControlCreator::CreateButton(this, kScrCarOps, 0x40100aef, 0x10, 0x132, 0x54, 0x40, 3);
    if (m_brake_btn) {
        SetManeuverButtonByBapViewoptionStatus();
        const int region = VAppConnectProxy::Instance()->GetRegionMode();
        if (region == 1 || region == 2) {
            connect(m_brake_btn, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBrakeButton()));
        } else {
            m_brake_btn->SetVisibility(false);
            hmi_wrapper_igdt_set_branch(0x10003de, 0xffff);
            hmi_wrapper_igdt_set_branch(0x10003df, 0xffff);
        }
    }

    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100aff, 0x125, 0x53, 0x6d, 99, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100b00, 0x125, 0x53, 0x6d, 99, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100b0d, 0x125, 300, 0x6d, 99, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100b0e, 0x125, 300, 0x6d, 99, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100b1b, 400, 0x53, 0x6d, 99, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100b1c, 400, 0x53, 0x6d, 99, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100b29, 400, 300, 0x6d, 99, 1);
    ControlCreator::CreateCompositeBackground(this, kScrCarOps, 0x40100b2a, 400, 300, 0x6d, 99, 1);
}

// 0x0014b888 VCarOpsPage::~vcar_ops
VCarOpsPage::~VCarOpsPage() {}

// 0x0014ae40 VCarOpsPage::Start
void VCarOpsPage::Start() {
    log_simple("HMI_RVC", " ==== HMI ==== HMI_RVC: vcar_ops page Start");
    InitData();
    VBasePage::Start();
}

// 0x00143288 VCarOpsPage::End
void VCarOpsPage::Stop() {
    log_simple("HMI_RVC", " ==== HMI ==== HMI_RVC: vcar_ops Page End");
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScrCarOps, 0);
}

// 0x001433d0 VCarOpsPage::getDiffSizeOfDiffVehicle
OpsPoint VCarOpsPage::GetDiffSizeOfDiffVehicle(uint8_t vehicleType, int imageType, uint8_t imageIndex) const {
    OpsPoint diff = {0, 0};
    int vIdx = static_cast<int>(vehicleType) - 1;
    if (vIdx < 0 || vIdx >= 26) vIdx = 0;
    const bool isMqb = (VPowerProxy::Instance()->GetPlatformType() == 2);
    if (imageType == 0) {
        if (imageIndex >= 25) return diff;
        const OpsPoint& pos = isMqb ? kOpsDiffMqbType0[vIdx][imageIndex] : kOpsDiffPqType0[vIdx][imageIndex];
        const OpsPoint& stdPos = kOpsStdType0[imageIndex];
        diff.x = static_cast<int16_t>(pos.x - stdPos.x);
        diff.y = static_cast<int16_t>(pos.y - stdPos.y);
    } else if (imageType == 1) {
        if (imageIndex >= 20) return diff;
        const OpsPoint& pos = isMqb ? kOpsDiffMqbType1[vIdx][imageIndex] : kOpsDiffPqType1[vIdx][imageIndex];
        const OpsPoint& stdPos = kOpsStdType1[imageIndex];
        diff.x = static_cast<int16_t>(pos.x - stdPos.x);
        diff.y = static_cast<int16_t>(pos.y - stdPos.y);
    }
    return diff;
}

// 0x0014382c VCarOpsPage::getSpecificAreaOfDiffVehicle
OpsRect VCarOpsPage::GetSpecificAreaOfDiffVehicle(uint8_t vehicleType, int imageType, uint8_t areaIndex,
                                                  uint8_t barIndex) const {
    OpsRect r = {0, 0, 0, 0};
    int vIdx = static_cast<int>(vehicleType) - 1;
    if (vIdx < 0 || vIdx >= 26) vIdx = 0;
    const bool isMqb = (VPowerProxy::Instance()->GetPlatformType() == 2);
    if (imageType == 0) {
        static const uint8_t kAreaType0Idx[4] = {3, 4, 11, 12};
        if (areaIndex >= 4) return r;
        const OpsPoint& p = isMqb ? kOpsDiffMqbType0[vIdx][kAreaType0Idx[areaIndex]]
                                  : kOpsDiffPqType0[vIdx][kAreaType0Idx[areaIndex]];
        const OpsAreaEntry& a = isMqb ? kOpsAreaMqb[vIdx][areaIndex] : kOpsAreaPq[vIdx][areaIndex];
        r.x = p.x;
        r.y = p.y;
        r.w = a.areaW;
        r.h = a.areaH;
    } else if (imageType == 1) {
        if (areaIndex >= 4 || barIndex >= 6) return r;
        const OpsAreaEntry& a = isMqb ? kOpsAreaMqb[vIdx][areaIndex] : kOpsAreaPq[vIdx][areaIndex];
        r = a.bar[barIndex];
    }
    return r;
}

// 0x00148b88 VCarOpsPage::SetMuteButtonByBapViewoptionStatus
void VCarOpsPage::SetMuteButtonByBapViewoptionStatus() {
    if (!m_mute_btn) return;
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    const uint8_t fsg = st.fsg[0x22].status;
    if (fsg == 2) {
        m_mute_btn->SetSelectIndex(st.opsMute ? 0 : 1);
        m_mute_btn->SetState(ButtonBase::STATE_NORMAL);
        m_mute_btn->SetVisibility(true);
    } else if (fsg == 1) {
        m_mute_btn->SetSelectIndex(st.opsMute ? 0 : 1);
        m_mute_btn->SetState(ButtonBase::STATE_DISABLED);
        m_mute_btn->SetVisibility(true);
    } else if (fsg == 0) {
        m_mute_btn->SetVisibility(false);
    }
}

// 0x00148cd4 VCarOpsPage::SetManeuverButtonByBapViewoptionStatus
void VCarOpsPage::SetManeuverButtonByBapViewoptionStatus() {
    if (!m_brake_btn) return;
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    const uint8_t fsg = st.fsg[0x82].status;
    if (fsg == 2 || fsg == 1) {
        const uint16_t idx = st.opsManeuver ? 1 : 0;
        hmi_wrapper_igdt_set_state(0x30005d0, idx);
        hmi_wrapper_igdt_set_state(0x30005d1, idx);
        hmi_wrapper_igdt_set_state(0x30005d2, idx);
        m_brake_btn->SetState(fsg == 2 ? ButtonBase::STATE_NORMAL : ButtonBase::STATE_DISABLED);
        m_brake_btn->SetVisibility(true);
    } else if (fsg == 0) {
        m_brake_btn->SetVisibility(false);
    }
}

// 0x00149b6c VCarOpsPage::UpdateSensorFaultIcon
void VCarOpsPage::UpdateSensorFaultIcon(int side) {
    const int layout = VBAPProxy::Instance()->GetOpsSensorLayout();
    const uint8_t* ptr = 0;
    uint32_t sw = 0;
    switch (side) {
    case 0:
        if (layout == 0) return;
        ptr = &m_stat[0];
        sw = 0x300060d;
        break;
    case 1:
        ptr = &m_stat[4];
        sw = (layout == 0) ? 0x3000611 : 0x3000610;
        break;
    case 2:
        if (layout == 0) return;
        ptr = &m_stat[12];
        sw = 0x300060e;
        break;
    case 3:
        if (layout == 0) return;
        ptr = &m_stat[8];
        sw = 0x300060f;
        break;
    default:
        return;
    }
    if (HasSideDefect(ptr)) hmi_wrapper_igdt_set_state(sw, 0);
    else if (HasSideBlocked(ptr)) hmi_wrapper_igdt_set_state(sw, 1);
    else hmi_wrapper_igdt_set_state(sw, 0xffff);
}

// 0x00149e90 VCarOpsPage::UpdateWarningBanner
void VCarOpsPage::UpdateWarningBanner() {
    bool defect = false;
    bool blocked = false;
    for (int i = 0; i < 16; ++i) {
        if (m_stat[i] == 0x0f) defect = true;
        else if (m_stat[i] == 0x0d) blocked = true;
    }
    if (defect) hmi_wrapper_igdt_set_text_id(0x265, 0x9a0b);
    else if (blocked) hmi_wrapper_igdt_set_text_id(0x265, 0x9ae1);
    else hmi_wrapper_igdt_set_text_id(0x265, 0x9bad);
}

// 0x00143c0c VCarOpsPage::Clear360SideSectors
void VCarOpsPage::Clear360SideSectors() {
    OpsPoint p;
    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 10);
    hmi_wrapper_igdt_set_xy(0x43000182, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x30005ef, 0xffff);
    hmi_wrapper_igdt_set_branch(0x10003e7, 0);
    hmi_wrapper_igdt_set_branch(0x10003ed, 0);

    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 13);
    hmi_wrapper_igdt_set_xy(0x43000183, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x30005f0, 0xffff);

    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 2);
    hmi_wrapper_igdt_set_xy(0x43000184, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x30005f1, 0xffff);
    hmi_wrapper_igdt_set_branch(0x10003ea, 0);
    hmi_wrapper_igdt_set_branch(0x10003f0, 0);

    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 5);
    hmi_wrapper_igdt_set_xy(0x43000185, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x30005f2, 0xffff);

    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 1, 10);
    hmi_wrapper_igdt_set_xy(0x4300019c, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x3000609, 0xffff);
    hmi_wrapper_igdt_set_state(0x300060a, 0xffff);
    hmi_wrapper_igdt_set_branch(0x10003e8, 0);
    hmi_wrapper_igdt_set_branch(0x10003e9, 0);
    hmi_wrapper_igdt_set_branch(0x10003ee, 0);
    hmi_wrapper_igdt_set_branch(0x10003ef, 0);

    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 1, 13);
    hmi_wrapper_igdt_set_xy(0x4300019a, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x3000607, 0xffff);
    hmi_wrapper_igdt_set_state(0x3000608, 0xffff);

    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 1, 2);
    hmi_wrapper_igdt_set_xy(0x43000198, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x3000605, 0xffff);
    hmi_wrapper_igdt_set_state(0x3000606, 0xffff);
    hmi_wrapper_igdt_set_branch(0x10003eb, 0);
    hmi_wrapper_igdt_set_branch(0x10003ec, 0);
    hmi_wrapper_igdt_set_branch(0x10003f1, 0);
    hmi_wrapper_igdt_set_branch(0x10003f2, 0);

    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 1, 5);
    hmi_wrapper_igdt_set_xy(0x43000196, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x3000603, 0xffff);
    hmi_wrapper_igdt_set_state(0x3000604, 0xffff);
}

// 0x00143f60 VCarOpsPage::DrawFrontRearSector
// DEVIATION: consolidates stock's 16 front/rear sector functions (0x143f60..0x1465bc).
void VCarOpsPage::DrawFrontRearSector(uint8_t dist, uint8_t stat, uint8_t tableIdx, uint32_t bgGroup,
                                      uint32_t barNormGroup, uint32_t barAltGroup, uint32_t bgSwitch,
                                      uint32_t barNormSwitch, uint32_t barAltSwitch, int maxSteps,
                                      bool is360Corner, bool is4k, bool isHrmQuirk) {
    const int mapped = MapSensorStatus(stat);
    const OpsPoint bgOff = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, tableIdx);
    hmi_wrapper_igdt_set_xy(bgGroup, bgOff.x, bgOff.y);
    const OpsPoint barOff = GetDiffSizeOfDiffVehicle(m_vehicle_type, 1, tableIdx);
    if (is4k) hmi_wrapper_igdt_set_xy(barNormGroup, barOff.x, barOff.y);

    if (mapped != 0 && mapped != 2) {
        // STOCK-QUIRK: 0x00145f58 (setHRM) returns early for status != 4.
        if (isHrmQuirk && mapped != 4) return;
        uint16_t bgState;
        if (is360Corner) bgState = (mapped == 4) ? 2 : 3;
        else bgState = (mapped == 4) ? 0 : 1;
        hmi_wrapper_igdt_set_state(bgSwitch, bgState);
        hmi_wrapper_igdt_set_state(barNormSwitch, 0xffff);
        hmi_wrapper_igdt_set_state(barAltSwitch, 0xffff);
        return;
    }

    const bool useNorm = (mapped == 0);
    hmi_wrapper_igdt_set_xy(useNorm ? barNormGroup : barAltGroup, barOff.x, barOff.y);
    hmi_wrapper_igdt_set_state(bgSwitch, is360Corner ? 2 : 0);
    hmi_wrapper_igdt_set_state(barNormSwitch, 0xffff);
    hmi_wrapper_igdt_set_state(barAltSwitch, 0xffff);

    const int step = DistanceToStep(dist, maxSteps);
    if (step >= 0) {
        hmi_wrapper_igdt_set_state(useNorm ? barNormSwitch : barAltSwitch, static_cast<uint16_t>(step));
    }
}

// 0x001468dc VCarOpsPage::DrawSideCornerSector
// DEVIATION: consolidates stock's 4 side-corner sector functions (0x1468dc, 0x147764, 0x147a1c, 0x1488ac).
void VCarOpsPage::DrawSideCornerSector(uint8_t dist, uint8_t stat, uint8_t tableIdx, uint32_t bgGroup,
                                       uint32_t barNormGroup, uint32_t barAltGroup, uint32_t bgSwitch,
                                       uint32_t barNormSwitch, uint32_t barAltSwitch) {
    const int mapped = MapSensorStatus(stat);
    const OpsPoint bgOff = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, tableIdx);
    hmi_wrapper_igdt_set_xy(bgGroup, bgOff.x, bgOff.y);
    const OpsPoint barOff = GetDiffSizeOfDiffVehicle(m_vehicle_type, 1, tableIdx);

    if (mapped != 0 && mapped != 2) {
        hmi_wrapper_igdt_set_state(bgSwitch, (mapped == 4) ? 0xffff : 1);
        hmi_wrapper_igdt_set_state(barNormSwitch, 0xffff);
        hmi_wrapper_igdt_set_state(barAltSwitch, 0xffff);
        return;
    }

    const bool useNorm = (mapped == 0);
    hmi_wrapper_igdt_set_xy(useNorm ? barNormGroup : barAltGroup, barOff.x, barOff.y);
    hmi_wrapper_igdt_set_state(bgSwitch, 0);
    hmi_wrapper_igdt_set_state(barNormSwitch, 0xffff);
    hmi_wrapper_igdt_set_state(barAltSwitch, 0xffff);

    const int step = DistanceToStep(dist, 6);
    if (step >= 0) {
        hmi_wrapper_igdt_set_state(useNorm ? barNormSwitch : barAltSwitch, static_cast<uint16_t>(step));
    }
}

// 0x00146b94 VCarOpsPage::DrawSideMidSector
// DEVIATION: consolidates stock's 4 side-middle 3-slice sector functions (0x146b94, 0x147178, 0x147cd4, 0x1482b4).
void VCarOpsPage::DrawSideMidSector(uint8_t dist, uint8_t stat, uint8_t areaIdx,
                                    uint32_t bgOkBase, uint32_t bgErrBase, int bgStretchBase,
                                    uint32_t barOkBase, uint32_t barAltBase, int barStretchBase,
                                    uint32_t brBg, uint32_t brOk, uint32_t brAlt) {
    const int mapped = MapSensorStatus(stat);
    const OpsRect bgRect = GetSpecificAreaOfDiffVehicle(m_vehicle_type, 0, areaIdx, 0);
    if (mapped != 0 && mapped != 2) {
        if (mapped == 4) {
            hmi_wrapper_igdt_set_branch(brBg, 0);
            hmi_wrapper_igdt_set_branch(brOk, 0);
            hmi_wrapper_igdt_set_branch(brAlt, 0);
            return;
        }
        StretchThreeSliceBar(bgRect, bgErrBase, bgErrBase + 1, bgErrBase + 2, bgStretchBase);
        hmi_wrapper_igdt_set_branch(brBg, 2);
        hmi_wrapper_igdt_set_branch(brOk, 0);
        hmi_wrapper_igdt_set_branch(brAlt, 0);
        return;
    }

    StretchThreeSliceBar(bgRect, bgOkBase, bgOkBase + 1, bgOkBase + 2, bgStretchBase);
    hmi_wrapper_igdt_set_branch(brBg, 1);
    hmi_wrapper_igdt_set_branch(brOk, 0);
    hmi_wrapper_igdt_set_branch(brAlt, 0);

    const int step = DistanceToStep(dist, 6);
    if (step < 0) return;
    const OpsRect barRect = GetSpecificAreaOfDiffVehicle(m_vehicle_type, 1, areaIdx, static_cast<uint8_t>(step));
    const uint32_t base = (mapped == 0 ? barOkBase : barAltBase) + static_cast<uint32_t>(step) * 3u;
    StretchThreeSliceBar(barRect, base, base + 1, base + 2, barStretchBase);
    hmi_wrapper_igdt_set_branch(mapped == 0 ? brOk : brAlt, static_cast<uint16_t>(step + 1));
}

// 0x0014a1a4 VCarOpsPage::DrawSideFaultOverlay
// DEVIATION: also covers 0x0014a338 (left side fault overlay).
void VCarOpsPage::DrawSideFaultOverlay(int side) {
    if (VBAPProxy::Instance()->GetOpsSensorLayout() != 2) return;
    if (side == 3) {
        if (!HasSideFault(&m_stat[8])) return;
        hmi_wrapper_igdt_set_state(0x30005ef, 1);
        hmi_wrapper_igdt_set_state(0x3000609, 0xffff);
        hmi_wrapper_igdt_set_state(0x300060a, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005f0, 1);
        hmi_wrapper_igdt_set_state(0x3000607, 0xffff);
        hmi_wrapper_igdt_set_state(0x3000608, 0xffff);
        StretchThreeSliceBar(GetSpecificAreaOfDiffVehicle(m_vehicle_type, 0, 2, 0),
                             0x4210162e, 0x4210162f, 0x42101630, 0x61);
        hmi_wrapper_igdt_set_branch(0x10003e7, 1);
        hmi_wrapper_igdt_set_branch(0x10003e8, 0);
        hmi_wrapper_igdt_set_branch(0x10003e9, 0);
        StretchThreeSliceBar(GetSpecificAreaOfDiffVehicle(m_vehicle_type, 0, 3, 0),
                             0x42101682, 0x42101683, 0x42101684, 0x59);
        hmi_wrapper_igdt_set_branch(0x10003ed, 1);
        hmi_wrapper_igdt_set_branch(0x10003ee, 0);
        hmi_wrapper_igdt_set_branch(0x10003ef, 0);
    } else if (side == 2) {
        if (!HasSideFault(&m_stat[12])) return;
        hmi_wrapper_igdt_set_state(0x30005f1, 1);
        hmi_wrapper_igdt_set_state(0x3000605, 0xffff);
        hmi_wrapper_igdt_set_state(0x3000606, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005f2, 1);
        hmi_wrapper_igdt_set_state(0x3000603, 0xffff);
        hmi_wrapper_igdt_set_state(0x3000604, 0xffff);
        StretchThreeSliceBar(GetSpecificAreaOfDiffVehicle(m_vehicle_type, 0, 0, 0),
                             0x42101658, 0x42101659, 0x4210165a, 0x61);
        hmi_wrapper_igdt_set_branch(0x10003ea, 1);
        hmi_wrapper_igdt_set_branch(0x10003eb, 0);
        hmi_wrapper_igdt_set_branch(0x10003ec, 0);
        StretchThreeSliceBar(GetSpecificAreaOfDiffVehicle(m_vehicle_type, 0, 1, 0),
                             0x421016ac, 0x421016ad, 0x421016ae, 0x59);
        hmi_wrapper_igdt_set_branch(0x10003f0, 1);
        hmi_wrapper_igdt_set_branch(0x10003f1, 0);
        hmi_wrapper_igdt_set_branch(0x10003f2, 0);
    }
}

// 0x0014a6d0 VCarOpsPage::DrawFrontFaultOverlay
void VCarOpsPage::DrawFrontFaultOverlay() {
    const int layout = VBAPProxy::Instance()->GetOpsSensorLayout();
    if (!HasSideFault(&m_stat[0])) return;
    if (layout == 1) {
        hmi_wrapper_igdt_set_state(0x30005ea, 1);
        hmi_wrapper_igdt_set_state(0x30005ed, 1);
        hmi_wrapper_igdt_set_state(0x30005ec, 1);
        hmi_wrapper_igdt_set_state(0x30005e9, 1);
    } else if (layout == 2) {
        hmi_wrapper_igdt_set_state(0x30005ea, 3);
        hmi_wrapper_igdt_set_state(0x30005ed, 1);
        hmi_wrapper_igdt_set_state(0x30005ec, 1);
        hmi_wrapper_igdt_set_state(0x30005e9, 3);
    }
    hmi_wrapper_igdt_set_state(0x30005ff, 0xffff);
    hmi_wrapper_igdt_set_state(0x3000600, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005f9, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005fa, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005f7, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005f8, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005fd, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005fe, 0xffff);
}

// 0x0014a4d0 VCarOpsPage::DrawRearFaultOverlay
void VCarOpsPage::DrawRearFaultOverlay() {
    const int layout = VBAPProxy::Instance()->GetOpsSensorLayout();
    if (!HasSideFault(&m_stat[4])) return;
    if (layout == 0) {
        hmi_wrapper_igdt_set_state(0x30005d9, 1);
        hmi_wrapper_igdt_set_state(0x30005dd, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005de, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005da, 1);
        hmi_wrapper_igdt_set_state(0x30005df, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005e0, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005dc, 1);
        hmi_wrapper_igdt_set_state(0x30005e1, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005e2, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005db, 1);
        hmi_wrapper_igdt_set_state(0x30005e3, 0xffff);
        hmi_wrapper_igdt_set_state(0x30005e4, 0xffff);
        return;
    }
    if (layout == 1) {
        hmi_wrapper_igdt_set_state(0x30005ee, 1);
        hmi_wrapper_igdt_set_state(0x30005e8, 1);
        hmi_wrapper_igdt_set_state(0x30005eb, 1);
        hmi_wrapper_igdt_set_state(0x30005e7, 1);
    } else if (layout == 2) {
        hmi_wrapper_igdt_set_state(0x30005ee, 3);
        hmi_wrapper_igdt_set_state(0x30005e8, 1);
        hmi_wrapper_igdt_set_state(0x30005eb, 1);
        hmi_wrapper_igdt_set_state(0x30005e7, 3);
    }
    hmi_wrapper_igdt_set_state(0x3000601, 0xffff);
    hmi_wrapper_igdt_set_state(0x3000602, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005f5, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005f6, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005fb, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005fc, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005f3, 0xffff);
    hmi_wrapper_igdt_set_state(0x30005f4, 0xffff);
}

// 0x0014a804 VCarOpsPage::RefreshAll
void VCarOpsPage::RefreshAll() {
    VBAPProxy* bap = VBAPProxy::Instance();
    const int layout = bap->GetOpsSensorLayout();
    const bool isMqb = (VPowerProxy::Instance()->GetPlatformType() == 2);
    const bool trailer = bap->GetCarStatus().opsTrailer;
    int vIdx = static_cast<int>(m_vehicle_type) - 1;
    if (vIdx < 0 || vIdx >= 26) vIdx = 0;

    if (layout == 0) {
        hmi_wrapper_igdt_set_branch(0x10003e4, 0);
        if (isMqb) {
            hmi_wrapper_igdt_set_state(0x30005e6, 0x1b);
            hmi_wrapper_igdt_set_state(0x30005e5, static_cast<uint16_t>(vIdx));
        } else {
            hmi_wrapper_igdt_set_state(0x30005e5, 0x1b);
            hmi_wrapper_igdt_set_state(0x30005e6, static_cast<uint16_t>(vIdx));
        }
        if (!trailer) {
            hmi_wrapper_igdt_set_branch(0x10003e5, 0);
            DrawFrontRearSector(m_dist[7], m_stat[7], 0x10, 0x4300016c, 0x43000170, 0x43000171,
                                0x30005d9, 0x30005dd, 0x30005de, 4, false, true, false);
            DrawFrontRearSector(m_dist[6], m_stat[6], 0x11, 0x4300016d, 0x43000172, 0x43000173,
                                0x30005da, 0x30005df, 0x30005e0, 11, false, true, false);
            DrawFrontRearSector(m_dist[4], m_stat[4], 0x12, 0x4300016f, 0x43000174, 0x43000175,
                                0x30005dc, 0x30005e1, 0x30005e2, 4, false, true, false);
            DrawFrontRearSector(m_dist[5], m_stat[5], 0x13, 0x4300016e, 0x43000176, 0x43000177,
                                0x30005db, 0x30005e3, 0x30005e4, 11, false, true, false);
            DrawRearFaultOverlay();
            return;
        }
        hmi_wrapper_igdt_set_branch(0x10003e5, 1);
        const OpsPoint& tp = isMqb ? kOpsTrailer4kMqb[vIdx] : kOpsTrailer4kPq[vIdx];
        hmi_wrapper_igdt_set_xy(0x4210160e, tp.x, tp.y);
        return;
    }

    hmi_wrapper_igdt_set_branch(0x10003e4, 1);
    if (isMqb) {
        hmi_wrapper_igdt_set_state(0x300060c, 0x1b);
        hmi_wrapper_igdt_set_state(0x300060b, static_cast<uint16_t>(vIdx));
    } else {
        hmi_wrapper_igdt_set_state(0x300060b, 0x1b);
        const int region = VAppConnectProxy::Instance()->GetRegionMode();
        if ((region == 0 || region == 1) && m_vehicle_type == 7) {
            m_vehicle_type = 0x13;
            vIdx = 0x12;
        }
        hmi_wrapper_igdt_set_state(0x300060c, static_cast<uint16_t>(vIdx));
    }

    if (!trailer) {
        hmi_wrapper_igdt_set_branch(0x10003e6, 0);
        if (layout == 1) {
            DrawFrontRearSector(m_dist[0], m_stat[0], 9, 0x4300017d, 0x43000192, 0x43000193,
                                0x30005ea, 0x30005ff, 0x3000600, 4, false, false, false);
            DrawFrontRearSector(m_dist[3], m_stat[3], 1, 0x4300017c, 0x43000190, 0x43000191,
                                0x30005e9, 0x30005fd, 0x30005fe, 4, false, false, false);
            DrawFrontRearSector(m_dist[1], m_stat[1], 8, 0x43000180, 0x4300018c, 0x4300018d,
                                0x30005ed, 0x30005f9, 0x30005fa, 8, false, false, false);
            DrawFrontRearSector(m_dist[2], m_stat[2], 0, 0x4300017f, 0x4300018a, 0x4300018b,
                                0x30005ec, 0x30005f7, 0x30005f8, 8, false, false, false);
            DrawFrontRearSector(m_dist[7], m_stat[7], 6, 0x4300017a, 0x43000186, 0x43000187,
                                0x30005e7, 0x30005f3, 0x30005f4, 4, false, false, false);
            DrawFrontRearSector(m_dist[4], m_stat[4], 14, 0x43000181, 0x43000194, 0x43000195,
                                0x30005ee, 0x3000601, 0x3000602, 4, false, false, false);
            DrawFrontRearSector(m_dist[5], m_stat[5], 15, 0x4300017b, 0x43000188, 0x43000189,
                                0x30005e8, 0x30005f5, 0x30005f6, 11, false, false, true);
            DrawFrontRearSector(m_dist[6], m_stat[6], 7, 0x4300017e, 0x4300018e, 0x4300018f,
                                0x30005eb, 0x30005fb, 0x30005fc, 11, false, false, false);
            Clear360SideSectors();
            DrawFrontFaultOverlay();
            DrawRearFaultOverlay();
        } else {
            DrawFrontRearSector(m_dist[0], m_stat[0], 9, 0x4300017d, 0x43000192, 0x43000193,
                                0x30005ea, 0x30005ff, 0x3000600, 6, true, false, false);
            DrawFrontRearSector(m_dist[3], m_stat[3], 1, 0x4300017c, 0x43000190, 0x43000191,
                                0x30005e9, 0x30005fd, 0x30005fe, 6, true, false, false);
            DrawFrontRearSector(m_dist[2], m_stat[2], 0, 0x4300017f, 0x4300018a, 0x4300018b,
                                0x30005ec, 0x30005f7, 0x30005f8, 8, false, false, false);
            DrawFrontRearSector(m_dist[1], m_stat[1], 8, 0x43000180, 0x4300018c, 0x4300018d,
                                0x30005ed, 0x30005f9, 0x30005fa, 8, false, false, false);
            DrawFrontRearSector(m_dist[4], m_stat[4], 14, 0x43000181, 0x43000194, 0x43000195,
                                0x30005ee, 0x3000601, 0x3000602, 6, true, false, false);
            DrawFrontRearSector(m_dist[7], m_stat[7], 6, 0x4300017a, 0x43000186, 0x43000187,
                                0x30005e7, 0x30005f3, 0x30005f4, 6, true, false, false);
            DrawFrontRearSector(m_dist[5], m_stat[5], 15, 0x4300017b, 0x43000188, 0x43000189,
                                0x30005e8, 0x30005f5, 0x30005f6, 11, false, false, true);
            DrawFrontRearSector(m_dist[6], m_stat[6], 7, 0x4300017e, 0x4300018e, 0x4300018f,
                                0x30005eb, 0x30005fb, 0x30005fc, 11, false, false, false);
            // Side sectors (RSV, RSVM, RSHM, RSH, LSV, LSVM, LSHM, LSH)
            DrawSideCornerSector(m_dist[8], m_stat[8], 10, 0x43000182, 0x4300019c, 0x4300019d,
                                 0x30005ef, 0x3000609, 0x300060a);
            DrawSideMidSector(m_dist[9], m_stat[9], 2, 0x4210162e, 0x42101631, 0x61,
                              0x42101634, 0x42101646, 0x5f, 0x10003e7, 0x10003e8, 0x10003e9);
            DrawSideMidSector(m_dist[10], m_stat[10], 3, 0x42101682, 0x42101685, 0x59,
                              0x42101688, 0x4210169a, 0x57, 0x10003ed, 0x10003ee, 0x10003ef);
            DrawSideCornerSector(m_dist[11], m_stat[11], 13, 0x43000183, 0x4300019a, 0x4300019b,
                                 0x30005f0, 0x3000607, 0x3000608);
            DrawSideCornerSector(m_dist[12], m_stat[12], 2, 0x43000184, 0x43000198, 0x43000199,
                                 0x30005f1, 0x3000605, 0x3000606);
            DrawSideMidSector(m_dist[13], m_stat[13], 0, 0x42101658, 0x4210165b, 0x61,
                              0x4210165e, 0x42101670, 0x5f, 0x10003ea, 0x10003eb, 0x10003ec);
            DrawSideMidSector(m_dist[14], m_stat[14], 1, 0x421016ac, 0x421016af, 0x59,
                              0x421016b2, 0x421016c4, 0x57, 0x10003f0, 0x10003f1, 0x10003f2);
            DrawSideCornerSector(m_dist[15], m_stat[15], 5, 0x43000185, 0x43000196, 0x43000197,
                                 0x30005f2, 0x3000603, 0x3000604);
            DrawFrontFaultOverlay();
            DrawRearFaultOverlay();
            DrawSideFaultOverlay(2);
            DrawSideFaultOverlay(3);
        }
        return;
    }

    // Trailer attached on 8K / 360: show trailer icon and front sensors only.
    hmi_wrapper_igdt_set_branch(0x10003e6, 1);
    const OpsPoint& tp = isMqb ? kOpsTrailer8kMqb[vIdx] : kOpsTrailer8kPq[vIdx];
    hmi_wrapper_igdt_set_xy(0x421016d6, tp.x, tp.y);
    if (layout == 1) {
        DrawFrontRearSector(m_dist[0], m_stat[0], 9, 0x4300017d, 0x43000192, 0x43000193,
                            0x30005ea, 0x30005ff, 0x3000600, 4, false, false, false);
        DrawFrontRearSector(m_dist[3], m_stat[3], 1, 0x4300017c, 0x43000190, 0x43000191,
                            0x30005e9, 0x30005fd, 0x30005fe, 4, false, false, false);
    } else if (layout == 2) {
        DrawFrontRearSector(m_dist[0], m_stat[0], 9, 0x4300017d, 0x43000192, 0x43000193,
                            0x30005ea, 0x30005ff, 0x3000600, 6, true, false, false);
        DrawFrontRearSector(m_dist[3], m_stat[3], 1, 0x4300017c, 0x43000190, 0x43000191,
                            0x30005e9, 0x30005fd, 0x30005fe, 6, true, false, false);
    }
    DrawFrontRearSector(m_dist[1], m_stat[1], 8, 0x43000180, 0x4300018c, 0x4300018d,
                        0x30005ed, 0x30005f9, 0x30005fa, 8, false, false, false);
    DrawFrontRearSector(m_dist[2], m_stat[2], 0, 0x4300017f, 0x4300018a, 0x4300018b,
                        0x30005ec, 0x30005f7, 0x30005f8, 8, false, false, false);
    DrawFrontFaultOverlay();
}

// 0x0014ac04 VCarOpsPage::InitData
void VCarOpsPage::InitData() {
    hmi_wrapper_igdt_set_text_id(0x266, 0x9c21);
    m_vehicle_type = VPowerProxy::Instance()->GetVehicleModel();

    OpsPoint p;
    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 20);
    hmi_wrapper_igdt_set_xy(0x430001a0, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x300060d, 0xffff);
    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 21);
    hmi_wrapper_igdt_set_xy(0x430001a1, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x300060e, 0xffff);
    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 22);
    hmi_wrapper_igdt_set_xy(0x430001a2, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x300060f, 0xffff);
    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 23);
    hmi_wrapper_igdt_set_xy(0x430001a3, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x3000610, 0xffff);
    p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 24);
    hmi_wrapper_igdt_set_xy(0x430001a4, p.x, p.y);
    hmi_wrapper_igdt_set_state(0x3000611, 0xffff);

    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    memcpy(m_stat, st.opsStat, sizeof(m_stat));
    UpdateSensorFaultIcon(0);
    UpdateSensorFaultIcon(1);
    UpdateSensorFaultIcon(2);
    UpdateSensorFaultIcon(3);
    UpdateWarningBanner();
    memcpy(m_dist, st.opsDist, sizeof(m_dist));
    RefreshAll();
}

// 0x0014aeac VCarOpsPage::ReceiveMsg
void VCarOpsPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBap || msg.grp != 0x70 || msg.sub != 1 || msg.len < 1) return;
    const uint8_t sel = msg.data[0];
    switch (sel) {
    case 0x00:
        SetMuteButtonByBapViewoptionStatus();
        return;
    case 0x01:
        if (msg.len >= 5) {
            m_dist[3] = msg.data[1];
            m_dist[2] = msg.data[2];
            m_dist[1] = msg.data[3];
            m_dist[0] = msg.data[4];
            RefreshAll();
        }
        return;
    case 0x02:
        if (msg.len >= 5) {
            m_dist[8] = msg.data[1];
            m_dist[9] = msg.data[2];
            m_dist[10] = msg.data[3];
            m_dist[11] = msg.data[4];
            RefreshAll();
        }
        return;
    case 0x03:
        if (msg.len >= 5) {
            m_dist[7] = msg.data[1];
            m_dist[6] = msg.data[2];
            m_dist[5] = msg.data[3];
            m_dist[4] = msg.data[4];
            RefreshAll();
        }
        return;
    case 0x04:
        if (msg.len >= 5) {
            m_dist[12] = msg.data[1];
            m_dist[13] = msg.data[2];
            m_dist[14] = msg.data[3];
            m_dist[15] = msg.data[4];
            RefreshAll();
        }
        return;
    case 0x05:
        if (msg.len >= 5) {
            m_stat[3] = msg.data[1];
            m_stat[2] = msg.data[2];
            m_stat[1] = msg.data[3];
            m_stat[0] = msg.data[4];
            OpsPoint p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 24);
            hmi_wrapper_igdt_set_xy(0x430001a4, p.x, p.y);
            p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 20);
            hmi_wrapper_igdt_set_xy(0x430001a0, p.x, p.y);
            UpdateSensorFaultIcon(0);
            UpdateWarningBanner();
            RefreshAll();
        }
        return;
    case 0x06:
        if (msg.len >= 5) {
            m_stat[8] = msg.data[1];
            m_stat[9] = msg.data[2];
            m_stat[10] = msg.data[3];
            m_stat[11] = msg.data[4];
            OpsPoint p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 22);
            hmi_wrapper_igdt_set_xy(0x430001a2, p.x, p.y);
            UpdateSensorFaultIcon(3);
            UpdateWarningBanner();
            RefreshAll();
        }
        return;
    case 0x07:
        if (msg.len >= 5) {
            m_stat[7] = msg.data[1];
            m_stat[6] = msg.data[2];
            m_stat[5] = msg.data[3];
            m_stat[4] = msg.data[4];
            OpsPoint p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 23);
            hmi_wrapper_igdt_set_xy(0x430001a3, p.x, p.y);
            UpdateSensorFaultIcon(1);
            UpdateWarningBanner();
            RefreshAll();
        }
        return;
    case 0x08:
        if (msg.len >= 5) {
            m_stat[12] = msg.data[1];
            m_stat[13] = msg.data[2];
            m_stat[14] = msg.data[3];
            m_stat[15] = msg.data[4];
            OpsPoint p = GetDiffSizeOfDiffVehicle(m_vehicle_type, 0, 21);
            hmi_wrapper_igdt_set_xy(0x430001a1, p.x, p.y);
            UpdateSensorFaultIcon(2);
            UpdateWarningBanner();
            RefreshAll();
        }
        return;
    case 0x09:
    case 0x4a:
        RefreshAll();
        return;
    case 0x0a:
        if (msg.len >= 2 && msg.data[1] == 0x82) {
            SetManeuverButtonByBapViewoptionStatus();
        }
        if (VBAPProxy::Instance()->GetFsgChanged()) {
            VBAPProxy::Instance()->SetFsgChanged(false);
            if (msg.len >= 2 && msg.data[1] == 0x22) {
                SetMuteButtonByBapViewoptionStatus();
            }
        }
        return;
    case 0xa7:
        SetManeuverButtonByBapViewoptionStatus();
        return;
    default:
        return;
    }
}

// 0x0014b79c VCarOpsPage::OnCancelButton
void VCarOpsPage::OnCancelButton() {
    VBAPProxy::Instance()->CloseOpsPopup();
}

// 0x0014b7ac VCarOpsPage::OnMuteButton
void VCarOpsPage::OnMuteButton() {
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->onSetApsMuteCmd(st.opsMute ? 0 : 1);
}

// 0x0014b7e0 VCarOpsPage::OniRvcBtnButton
void VCarOpsPage::OniRvcBtnButton() {
    if (VPowerProxy::Instance()->GetRvcCoded() == 0) return;
    VBAPProxy::Instance()->OnSetBAPOPSPopUp(3, 5);
}

// 0x0014b818 VCarOpsPage::OnBrakeButton
void VCarOpsPage::OnBrakeButton() {
    const CarStatus st = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->onSetApsManeuverCmd(st.opsManeuver ? 0 : 1);
}
