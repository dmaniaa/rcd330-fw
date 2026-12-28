// Stock source: display/page/climate/vClimate_seatheater_popup.cpp
#include "display/page/climate/vClimate_seatheater_popup.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "service/osal/osal_api.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const char kFile[] = "display/page/climate/vClimate_seatheater_popup.cpp";
const uint8_t kScrSeatPopup = 0xa5;
const uint8_t kPopSeatSlot = 0x8d;

uint32_t SeatAccentColor() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

} // namespace

// 0x002b9b80 VClimateSeatheaterPopupPage::VClimateSeatheaterPopupPage
VClimateSeatheaterPopupPage::VClimateSeatheaterPopupPage()
    : m_hideTimer(0),
      m_leftBtnBg(0), m_rightBtnBg(0),
      m_contentBgView(0), m_contentActBgView(0),
      m_leftContentView(0), m_midContentView(0), m_rightContentView(0),
      m_leftContentSel(0), m_rightContentSel(0),
      m_leftUpIcon(0), m_leftDownIcon(0), m_rightUpIcon(0), m_rightDownIcon(0),
      m_btnMidWheel(0),
      m_leftCountdown(250), m_rightCountdown(250),
      m_savedDisplayMode(1),
      m_leftClosed(false), m_rightClosed(false) {
    const uint32_t accent = SeatAccentColor();
    hmi_wrapper_igdt_set_color(0x42105223, accent);
    hmi_wrapper_igdt_set_color(0x42105227, accent);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setInterval(20);
    connect(m_hideTimer, SIGNAL(timeout()), this, SLOT(OnHideTimeOut()));

    ControlCreator::CreateComposite(this, kScrSeatPopup, 0x4010234a, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateComposite(this, kScrSeatPopup, 0x4010234d, 0, 0x18c, 800, 0x54, 3);
    m_leftBtnBg = ControlCreator::CreateComposite(this, kScrSeatPopup, 0x40102350, -20, 0x130, 0x17c, 0xb9, 3);
    ControlCreator::CreateComposite(this, kScrSeatPopup, 0x40102387, 0x15f, 0x184, 0x62, 0x5d, 3);
    m_rightBtnBg = ControlCreator::CreateComposite(this, kScrSeatPopup, 0x4010238e, 0x1b8, 0x130, 0x17c, 0xb9, 3);
    ControlCreator::CreateComposite(this, kScrSeatPopup, 0x40102384, 0x13, 0x18a, 0x137, 3, 1);
    ControlCreator::CreateComposite(this, kScrSeatPopup, 0x401023c1, 0x1d6, 0x18a, 0x137, 3, 1);

    m_contentBgView = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x41000080);
    m_contentActBgView = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x41000081);
    m_leftContentView = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x41000082);
    m_midContentView = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x41000084);
    m_rightContentView = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x41000086);
    m_leftContentSel = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x41000083);
    m_rightContentSel = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x41000087);
    m_leftUpIcon = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x43000298);
    m_leftDownIcon = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x43000294);
    m_rightUpIcon = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x430002a1);
    m_rightDownIcon = ControlCreator::CreateDynamicItem(this, kScrSeatPopup, 0x4300029d);

    struct SeatBtnSpec { uint32_t tag; int x, y, w, h, form; const char* slot; };
    static const SeatBtnSpec kBtns[16] = {
        {0x4010236b, 0x38,  0x148, 0x4b, 0x37, 3, SLOT(OnLeftUpOffClicked())},
        {0x40102378, 0x85,  0x13e, 0x45, 0x53, 0, SLOT(OnLeftUp1Clicked())},
        {0x4010237c, 0xcb,  0x13e, 0x45, 0x53, 0, SLOT(OnLeftUp2Clicked())},
        {0x40102380, 0x111, 0x13e, 0x45, 0x53, 0, SLOT(OnLeftUp3Clicked())},
        {0x40102352, 0x38,  0x197, 0x4b, 0x37, 3, SLOT(OnLeftDownOffClicked())},
        {0x4010235e, 0x85,  0x18d, 0x45, 0x53, 0, SLOT(OnLeftDown1Clicked())},
        {0x40102362, 0xcb,  0x18d, 0x45, 0x53, 0, SLOT(OnLeftDown2Clicked())},
        {0x40102366, 0x111, 0x18d, 0x45, 0x53, 0, SLOT(OnLeftDown3Clicked())},
        {0x401023a9, 0x1b8, 0x148, 0x4b, 0x37, 3, SLOT(OnRightUpOffClicked())},
        {0x401023b5, 0x20e, 0x13e, 0x45, 0x53, 0, SLOT(OnRightUp1Clicked())},
        {0x401023b9, 0x254, 0x13e, 0x45, 0x53, 0, SLOT(OnRightUp2Clicked())},
        {0x401023bd, 0x29a, 0x13e, 0x45, 0x53, 0, SLOT(OnRightUp3Clicked())},
        {0x40102390, 0x1b8, 0x197, 0x4b, 0x37, 3, SLOT(OnRightDownOffClicked())},
        {0x4010239c, 0x20e, 0x18d, 0x45, 0x53, 0, SLOT(OnRightDown1Clicked())},
        {0x401023a0, 0x254, 0x18d, 0x45, 0x53, 0, SLOT(OnRightDown2Clicked())},
        {0x401023a4, 0x29a, 0x18d, 0x45, 0x53, 0, SLOT(OnRightDown3Clicked())},
    };
    for (int i = 0; i < 16; ++i) {
        IgdtButton* b = ControlCreator::CreateButton(this, kScrSeatPopup, kBtns[i].tag,
                                                     kBtns[i].x, kBtns[i].y, kBtns[i].w, kBtns[i].h, kBtns[i].form);
        if (b) {
            b->SetVisibility(true);
            connect(b, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kBtns[i].slot);
        }
    }

    m_btnMidWheel = ControlCreator::CreateSelectButton(this, kScrSeatPopup, 0x40102388, 0x167, 0x18d, 0x51, 0x4b, 0);
    if (m_btnMidWheel) {
        m_btnMidWheel->SetVisibility(true);
        m_btnMidWheel->SetSelectIndex(0);
        connect(m_btnMidWheel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnMidWheelClicked()));
    }
}

VClimateSeatheaterPopupPage::~VClimateSeatheaterPopupPage() {}

void VClimateSeatheaterPopupPage::RefreshView() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool showLeft = car.climSeatPopup[0] != 0;
    const bool showLeftDual = showLeft && car.climSeatPopup[1] != 0;
    const bool showRight = car.climSeatPopup[2] != 0;
    const bool showRightDual = showRight && car.climSeatPopup[3] != 0;
    const bool showMid = car.climFuncSwHeater != 0 && (showLeft || car.climSeatPopup[1] != 0);
    // Stock 0x002bb8e0 / 0x002b9a34: branch child 0 is visible, child 1 is empty/hidden.
    if (m_leftBtnBg) {
        m_leftBtnBg->SetY(showLeftDual ? 0x130 : 0x184);
        m_leftBtnBg->SetSize(0x17c, showLeftDual ? 0xb9 : 0x65);
    }
    if (m_rightBtnBg) {
        m_rightBtnBg->SetY(showRightDual ? 0x130 : 0x184);
        m_rightBtnBg->SetSize(0x17c, showRightDual ? 0xb9 : 0x65);
    }
    if (m_leftContentView) m_leftContentView->SetDynIndex(showLeft ? 0 : 1);
    if (m_rightContentView) m_rightContentView->SetDynIndex(showRight ? 0 : 1);
    if (m_midContentView) m_midContentView->SetDynIndex(showMid ? 0 : 1);
    if (m_leftContentSel) m_leftContentSel->SetDynIndex(showLeftDual ? 1 : 0);
    if (m_rightContentSel) m_rightContentSel->SetDynIndex(showRightDual ? 1 : 0);
    // Stock 0x002b9290..0x002b93f8 + 0x002bbf64:
    //   0x50 (climSeatFR) -> left up (ventilation, 0x43000298)
    //   0x52 (climSeatRR) -> left down (heating, 0x43000294)
    //   0x51 (climSeatRL) -> right up (ventilation, 0x430002a1)
    //   0x4f (climSeatFL) -> right down (heating, 0x4300029d)
    if (m_leftUpIcon) m_leftUpIcon->SetDynIndex(car.climSeatFR <= 3 ? car.climSeatFR : 0);
    if (m_leftDownIcon) m_leftDownIcon->SetDynIndex(car.climSeatRR <= 3 ? car.climSeatRR : 0);
    if (m_rightUpIcon) m_rightUpIcon->SetDynIndex(car.climSeatRL <= 3 ? car.climSeatRL : 0);
    if (m_rightDownIcon) m_rightDownIcon->SetDynIndex(car.climSeatFL <= 3 ? car.climSeatFL : 0);
    if (m_btnMidWheel) {
        m_btnMidWheel->SetState(car.climFuncSwHeater == 2 ? 0 : 2);
        m_btnMidWheel->SetSelectIndex(car.climSwHeater[0] != 0 ? 1 : 0);
    }
}

// 0x002bbe9c VClimateSeatheaterPopupPage::Start
void VClimateSeatheaterPopupPage::Start() {
    VBasePage::Start();
    log_simple("INFO", " ==== HMI ==== INFO: ********vClimate_seatheater_popup Start\n");
    printlog(3, "INFO", kFile, "Start", 0x249, " ==== HMI ==== INFO: ********vClimate_seatheater_popup Start\n");
    VDisplayProxy::Instance()->AddPopupRect(0, 0, 800, 0x1e0);
    // Stock 0x002bbe68: hide full-screen 800x480 black backdrop (branch 0x41000080 -> child 1 empty).
    if (m_contentBgView) m_contentBgView->SetDynIndex(1);
    if (m_contentActBgView) m_contentActBgView->SetDynIndex(0);
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    m_savedDisplayMode = car.climDisplayMode;
    const int ticks = (m_savedDisplayMode >= 2 && m_savedDisplayMode <= 4) ? 500 : 250;
    m_leftCountdown = ticks;
    m_rightCountdown = ticks;
    m_leftClosed = false;
    m_rightClosed = false;
    RefreshView();
    if (m_hideTimer) m_hideTimer->start();
}

// 0x002b8f88 VClimateSeatheaterPopupPage::Stop
void VClimateSeatheaterPopupPage::Stop() {
    VBasePage::Stop();
    log_simple("INFO", " ==== HMI ==== INFO: ********vClimate_seatheater_popup End\n");
    printlog(3, "INFO", kFile, "Stop", 0x26a, " ==== HMI ==== INFO: ********vClimate_seatheater_popup End\n");
    if (VDisplayProxy::Instance()->GetPopPageState(kPopSeatSlot) != VDisplayProxy::kPopShown) {
        VBAPProxy* bap = VBAPProxy::Instance();
        const CarStatus car = bap->GetCarStatus();
        uint32_t word = 0x0f0f0f04u;
        if (car.climSeatPopup[0] != 0) {
            word = car.climSeatPopup[1] != 0 ? 0x030f0204u : 0x0f0f0204u;
            bap->OnSetBAPClimateCMD(word, 0x0f);
            bap->SetSeatPopupFlag(0, 0);
            bap->SetSeatPopupFlag(1, 0);
        }
        if (car.climSeatPopup[2] != 0) {
            word = (word & 0xff00ffffu) | 0x00020000u;
            bap->OnSetBAPClimateCMD(word, car.climSeatPopup[3] != 0 ? 3 : 0x0f);
            bap->SetSeatPopupFlag(2, 0);
            bap->SetSeatPopupFlag(3, 0);
        }
    }
    VDisplayProxy::Instance()->ClearPopupRects();
    if (m_hideTimer) m_hideTimer->stop();
}

// 0x002bc2d0 VClimateSeatheaterPopupPage::OnHideTimeOut
void VClimateSeatheaterPopupPage::OnHideTimeOut() {
    VBAPProxy* bap = VBAPProxy::Instance();
    CarStatus car = bap->GetCarStatus();
    if (car.climSeatPopup[0] == 0 && car.climSeatPopup[2] == 0) {
        VDisplayProxy::Instance()->ForceClosePage(kPopSeatSlot);
        return;
    }
    if (!m_leftClosed) {
        if (--m_leftCountdown < 0 && car.climSeatPopup[0] != 0) {
            if (car.climSeatPopup[2] == 0) {
                VDisplayProxy::Instance()->ForceClosePage(kPopSeatSlot);
                return;
            }
            bap->OnSetBAPClimateCMD(car.climSeatPopup[1] != 0 ? 0x030f0204u : 0x0f0f0204u, 0x0f);
            bap->SetSeatPopupFlag(0, 0);
            bap->SetSeatPopupFlag(1, 0);
            m_leftClosed = true;
            RefreshView();
            car = bap->GetCarStatus();
        }
    }
    if (!m_rightClosed) {
        if (--m_rightCountdown < 0 && car.climSeatPopup[2] != 0) {
            if (car.climSeatPopup[0] == 0) {
                VDisplayProxy::Instance()->ForceClosePage(kPopSeatSlot);
                return;
            }
            bap->OnSetBAPClimateCMD(0x0f020f04u, car.climSeatPopup[3] != 0 ? 3 : 0x0f);
            bap->SetSeatPopupFlag(2, 0);
            bap->SetSeatPopupFlag(3, 0);
            m_rightClosed = true;
            RefreshView();
            car = bap->GetCarStatus();
        }
    }
    if (m_savedDisplayMode != car.climDisplayMode) {
        VDisplayProxy::Instance()->ForceClosePage(kPopSeatSlot);
    }
}

void VClimateSeatheaterPopupPage::SendSeatLevel(uint8_t seatIdx, uint8_t level, bool leftSide) {
    VBAPProxy::Instance()->OnSetBAPClimateSeatHeaterLevel(seatIdx, level);
    if (leftSide) m_leftCountdown = 250;
    else m_rightCountdown = 250;
}

void VClimateSeatheaterPopupPage::OnLeftUpOffClicked() { SendSeatLevel(1, 0, true); }
void VClimateSeatheaterPopupPage::OnLeftUp1Clicked() { SendSeatLevel(1, 1, true); }
void VClimateSeatheaterPopupPage::OnLeftUp2Clicked() { SendSeatLevel(1, 2, true); }
void VClimateSeatheaterPopupPage::OnLeftUp3Clicked() { SendSeatLevel(1, 3, true); }
void VClimateSeatheaterPopupPage::OnLeftDownOffClicked() { SendSeatLevel(3, 0, true); }
void VClimateSeatheaterPopupPage::OnLeftDown1Clicked() { SendSeatLevel(3, 1, true); }
void VClimateSeatheaterPopupPage::OnLeftDown2Clicked() { SendSeatLevel(3, 2, true); }
void VClimateSeatheaterPopupPage::OnLeftDown3Clicked() { SendSeatLevel(3, 3, true); }
void VClimateSeatheaterPopupPage::OnRightUpOffClicked() { SendSeatLevel(2, 0, false); }
void VClimateSeatheaterPopupPage::OnRightUp1Clicked() { SendSeatLevel(2, 1, false); }
void VClimateSeatheaterPopupPage::OnRightUp2Clicked() { SendSeatLevel(2, 2, false); }
void VClimateSeatheaterPopupPage::OnRightUp3Clicked() { SendSeatLevel(2, 3, false); }
void VClimateSeatheaterPopupPage::OnRightDownOffClicked() { SendSeatLevel(4, 0, false); }
void VClimateSeatheaterPopupPage::OnRightDown1Clicked() { SendSeatLevel(4, 1, false); }
void VClimateSeatheaterPopupPage::OnRightDown2Clicked() { SendSeatLevel(4, 2, false); }
void VClimateSeatheaterPopupPage::OnRightDown3Clicked() { SendSeatLevel(4, 3, false); }

// 0x002b99b0 VClimateSeatheaterPopupPage::OnMidWheelClicked
void VClimateSeatheaterPopupPage::OnMidWheelClicked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    VBAPProxy::Instance()->OnSetBAPClimateSteeringWheelHeater(car.climSwHeater[0] != 0 ? 0 : 1);
    m_leftCountdown = 250;
    m_rightCountdown = 250;
}

// 0x002bbf64 VClimateSeatheaterPopupPage::OnReceiveMsg
void VClimateSeatheaterPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x0a || sel == 0x2b || sel == 0x40 || (sel >= 0x4f && sel <= 0x52)) {
            if (sel == 0x50 || sel == 0x52) m_leftCountdown = 250;
            if (sel == 0x4f || sel == 0x51) m_rightCountdown = 250;
            RefreshView();
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

// 0x002b91e4 VClimateSeatheaterPopupPage::IgdtKeyHandler
unsigned VClimateSeatheaterPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const uint8_t s = static_cast<uint8_t>(ev->code & 0x0f);
    const bool closeKey = (key == 1 || key == 2 || key == 4 || key == 5 || key == 10 ||
                           (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2));
    if (closeKey && (s == 4 || s == 5)) {
        VDisplayProxy::Instance()->ForceClosePage(kPopSeatSlot);
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}
