// Stock source: display/page/climate/vClimate_main.cpp
#include "display/page/climate/vClimate_main.h"

#include <stdio.h>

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
#include "display/controls/controlparts/vdropdownctrl.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vlpushupctrl.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/car/vcarsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrClimateMain = 0x1f;

const uint32_t kAccentTags[33] = {
    0x42101888, 0x42101889, 0x4210188a, 0x42101895, 0x4210189f, 0x421018a0,
    0x421018aa, 0x421018ab, 0x421018b6, 0x421018f2, 0x421018c0, 0x421018ca,
    0x421018e7, 0x42101975, 0x42101976, 0x42101977, 0x42101978, 0x42101979,
    0x4210197a, 0x4210197b, 0x4210197c, 0x4210197d, 0x421019a6, 0x421019a7,
    0x421019a8, 0x421019a9, 0x421019aa, 0x421019ab, 0x421019ac, 0x421019ad,
    0x421019ae, 0x42101957, 0x42101988,
};

// 0x00446e84 kCarSprites
const int kCarSprites[25] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 10, 13, 14, 0, 15, 10, 0, 0, 0, 16, 17, 18, 19, 0, 20
};

// 0x00447144 kArrowBases
const int kArrowBases[25] = {
    4, 8, 12, 16, 20, 24, 28, 32, 36, 44, 40, 52, 56, 0, 60, 40, 0, 0, 0, 64, 68, 72, 76, 0, 80
};

// 0x00446d64 kControlBarWidths: {first_w, other_w, setup_w} for count 0..6
const int kControlBarWidths[7][3] = {
    {0, 0, 800},
    {132, 121, 668},
    {132, 121, 574},
    {132, 121, 426},
    {132, 121, 305},
    {132, 121, 184},
    {124, 112, 116},
};

uint32_t ClimateMainAccent() {
    if (VAppConnectProxy::Instance()->GetRegionMode() == 2) {
        return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    return 0xffe6be00u;
}

void FormatZoneTemp(const uint8_t raw[3], IgdtTextItem* item, bool rear,
                    uint16_t* outTenths, bool* outWarm) {
    uint16_t val = static_cast<uint16_t>((static_cast<uint16_t>(raw[0]) << 8) | raw[1]);
    const uint8_t unit = raw[2];
    bool warm = false;
    char buf[32] = {0};
    if (unit == 0) {
        if (val < 1000) {
            val = 1000;
            warm = false;
        } else if (val >= 0xddf) {
            val = 0xdde;
            warm = true;
        } else {
            val = static_cast<uint16_t>((val / 10) * 10);
            warm = val >= 0x899;
        }
        if (item) {
            if (val == 1000) item->SetText(0xb6u);
            else if (val == 0xdde) item->SetText(0xb3u);
            else {
                snprintf(buf, sizeof(buf), "%u.%u\xe2\x84\x83",
                         static_cast<unsigned>(val / 100),
                         static_cast<unsigned>((val % 100) / 10));
                item->SetText(buf);
            }
        }
    } else if (unit == 1) {
        if (val < 5000) {
            val = 5000;
            warm = false;
        } else if (val >= 0x25e5) {
            val = 0x25e4;
            warm = true;
        } else {
            val = static_cast<uint16_t>((val / 25) * 25);
            warm = val >= 0x1c21;
        }
        if (item) {
            if (val == 5000) item->SetText(rear ? 0xb9u : 0xb6u);
            else if (val == 0x25e4) item->SetText(rear ? 0xbcu : 0xb3u);
            else {
                snprintf(buf, sizeof(buf), "%u\xe2\x84\x89", static_cast<unsigned>(val / 100));
                item->SetText(buf);
            }
        }
    }
    if (outTenths) *outTenths = val;
    if (outWarm) *outWarm = warm;
}

} // namespace

// 0x002776b0 VClimateMainPage::VClimateMainPage
VClimateMainPage::VClimateMainPage()
    : m_carModel(0), m_arrowBase(0), m_isExport(false), m_rearTemp(0), m_rearUnit(0),
      m_hideTimer(this),
      m_pClimateMode(0), m_pArrowTop(0), m_pArrowCoTop(0),
      m_pArrowMid(0), m_pArrowCoMid(0), m_pArrowBottom(0), m_pArrowCoBottom(0),
      m_pArrowRearMid(0), m_pArrowCoRearMid(0), m_pArrowRearBottom(0), m_pArrowCoRearBottom(0),
      m_pDriverTemp(0), m_pCoDriverTemp(0), m_tempBg(0), m_coTempBg(0), m_topModeBg(0),
      m_rearTempBg(0), m_rearDecBtn(0), m_rearIncBtn(0), m_rearTempText(0),
      m_btnOff(0), m_btnOffSingle(0), m_btnSync(0), m_btnRear(0), m_btnPureAir(0),
      m_btnHeater(0), m_btnParkheater(0), m_btnSetup(0), m_btnWindowHeater(0), m_btnSteerWheel(0),
      m_pushUp(0), m_puWindow(0), m_puSteering(0),
      m_btnDdProFront(0), m_btnDdProRear(0), m_ddProFront(0), m_ddProRear(0) {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    m_isExport = (region == 1 || region == 2);

    const uint32_t accent = ClimateMainAccent();
    for (unsigned i = 0; i < sizeof(kAccentTags) / sizeof(kAccentTags[0]); ++i) {
        hmi_wrapper_igdt_set_color(kAccentTags[i], accent);
    }

    m_carModel = VPowerProxy::Instance()->GetVehicleModel();
    if (m_carModel >= 2 && m_carModel < 27) {
        m_arrowBase = kArrowBases[m_carModel - 2];
    }

    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100b74, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100b89, 0, 0x182, 800, 0x5e, 3);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100b8a, 0, 0x182, 800, 0x5e, 1);

    m_pClimateMode = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001b0);
    m_pArrowTop = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001a6);
    m_pArrowCoTop = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001a7);
    m_pArrowMid = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001a8);
    m_pArrowCoMid = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001a9);
    m_pArrowBottom = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001aa);
    m_pArrowCoBottom = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001ab);
    m_pArrowRearMid = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001ac);
    m_pArrowCoRearMid = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001ad);
    m_pArrowRearBottom = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001ae);
    m_pArrowCoRearBottom = ControlCreator::CreateDynamicItem(this, kScrClimateMain, 0x430001af);
    VDynamicItem* dynItems[11] = {
        m_pClimateMode, m_pArrowTop, m_pArrowCoTop, m_pArrowMid, m_pArrowCoMid,
        m_pArrowBottom, m_pArrowCoBottom, m_pArrowRearMid, m_pArrowCoRearMid,
        m_pArrowRearBottom, m_pArrowCoRearBottom
    };
    for (int i = 0; i < 11; ++i) {
        if (dynItems[i]) dynItems[i]->SetVisibility(false);
    }

    m_pDriverTemp = new IgdtTextItem(0xf3, 0x3d, 0x59, 0x1c, 0x279, 0, 0, 0, 0, 0x451002a9, 0x40100b75, 0x40100b75);
    m_pDriverTemp->SetVisibility(false);
    AddChild(m_pDriverTemp);

    m_pCoDriverTemp = new IgdtTextItem(0x1e1, 0x3d, 0x59, 0x1c, 0x27a, 0, 0, 0, 0, 0x451002aa, 0x40100b77, 0x40100b77);
    m_pCoDriverTemp->SetVisibility(false);
    AddChild(m_pCoDriverTemp);

    m_rearTempBg = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100b79, 0x158, 0x13f, 0x71, 0x41, 3);
    m_rearDecBtn = ControlCreator::CreateButton(this, kScrClimateMain, 0x40100b7a, 0x13f, 0x13f, 0x51, 0x41, 0);
    m_rearIncBtn = ControlCreator::CreateButton(this, kScrClimateMain, 0x40100b80, 400, 0x13f, 0x51, 0x41, 0);
    if (const IgdtNode* rNode = ControlCreator::GetElementRoot(kScrClimateMain, 0x40100b86)) {
        m_rearTempText = ControlCreator::CreateText(rNode, 0);
        if (m_rearTempText) AddChild(m_rearTempText);
    }
    if (m_rearTempBg) m_rearTempBg->SetVisibility(false);
    if (m_rearTempText) m_rearTempText->SetVisibility(false);
    if (m_rearDecBtn) {
        m_rearDecBtn->SetVisibility(false);
        connect(m_rearDecBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnRearTemDecreaseBtnClick()));
    }
    if (m_rearIncBtn) {
        m_rearIncBtn->SetVisibility(false);
        connect(m_rearIncBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnRearTemIncreaseBtnClick()));
    }

    m_btnOff = ControlCreator::CreateSelectButton(kScrClimateMain, 0x40100b9d, 0x176, 0x18c, 0x79, 0x54, 3);
    if (m_btnOff) {
        AddChild(m_btnOff);
        m_btnOff->SetCenterAligned(true);
        connect(m_btnOff, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOFFButtonClick()));
    }
    m_btnOffSingle = ControlCreator::CreateSelectButton(kScrClimateMain, 0x40100bc1, 0x176, 0x18c, 0x79, 0x54, 3);
    if (m_btnOffSingle) {
        AddChild(m_btnOffSingle);
        m_btnOffSingle->SetCenterAligned(true);
        connect(m_btnOffSingle, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOFFButtonClick()));
    }
    m_btnSync = ControlCreator::CreateSelectButton(kScrClimateMain, 0x40100ba3, 0x1ef, 0x18c, 0x79, 0x54, 3);
    if (m_btnSync) {
        AddChild(m_btnSync);
        m_btnSync->SetCenterAligned(true);
        connect(m_btnSync, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSyncButtonClick()));
    }
    m_btnRear = ControlCreator::CreateSelectButton(kScrClimateMain, 0x40100ba9, 0x268, 0x18c, 0x79, 0x54, 3);
    if (m_btnRear) {
        AddChild(m_btnRear);
        m_btnRear->SetCenterAligned(true);
        connect(m_btnRear, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnRearLockButtonClick()));
    }
    m_btnPureAir = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100bbb, 100, 0x18c, 0xc3, 0x54, 3);
    if (m_btnPureAir) {
        m_btnPureAir->SetCenterAligned(true);
        connect(m_btnPureAir, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnPureAirButtonClick()));
    }
    m_btnHeater = ControlCreator::CreateButton(this, kScrClimateMain, 0x40100bb5, 0x131, 0x18c, 0xc3, 0x54, 3);
    if (m_btnHeater) {
        m_btnHeater->SetCenterAligned(true);
        connect(m_btnHeater, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnHeaterButtonClick()));
    }
    m_btnParkheater = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100b8b, 0, 0x18c, 0x84, 0x54, 3);
    if (m_btnParkheater) {
        m_btnParkheater->SetCenterAligned(true);
        connect(m_btnParkheater, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnParkHeaterClick()));
    }
    m_btnSetup = ControlCreator::CreateButton(kScrClimateMain, 0x40100baf, 0x176, 0x18c, 0x1aa, 0x54, 3);
    if (m_btnSetup) {
        AddChild(m_btnSetup);
        m_btnSetup->SetText(0, 0xb1d5u);
        if (IgdtTextItem* t = m_btnSetup->GetTextItem(0)) {
            t->SetGlowIds(0x4210022f, 0x42100230, 0x42100231);
        }
        connect(m_btnSetup, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSetupClick()));
    }
    m_btnWindowHeater = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100b91, 0x84, 0x18c, 0x79, 0x54, 3);
    if (m_btnWindowHeater) {
        m_btnWindowHeater->SetCenterAligned(true);
        connect(m_btnWindowHeater, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnWindowHeaterClick()));
    }
    m_btnSteerWheel = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100b97, 0xfd, 0x18c, 0x79, 0x54, 3);
    if (m_btnSteerWheel) {
        m_btnSteerWheel->SetCenterAligned(true);
        connect(m_btnSteerWheel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSteerHeaterClick()));
    }

    m_puWindow = ControlCreator::CreateSelectButton(kScrClimateMain, 0x40100bd5, 0x23b, 0x113, 0x70, 0x3d, 0);
    m_puSteering = ControlCreator::CreateSelectButton(kScrClimateMain, 0x40100bd9, 0x23b, 0x150, 0x70, 0x3d, 0);
    CompositeItem* puBg = ControlCreator::CreateComposite(kScrClimateMain, 0x40100bd3, 0x230, 0x108, 0x86, 0x8f, 3);
    m_pushUp = new VlpushupCtrl(0x1000421, 0x40100bd2, puBg, 0);
    if (m_puWindow) {
        AddChild(m_puWindow);
        connect(m_puWindow, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnWindowPushButtonClick()));
    }
    if (m_puSteering) {
        AddChild(m_puSteering);
        connect(m_puSteering, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSteeringPushButtonClick()));
    }
    AddChild(m_pushUp);

    m_btnDdProFront = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100bc7, 0x2af, 0x2a, 0x82, 0x41, 3);
    if (m_btnDdProFront) {
        m_btnDdProFront->SetVisibility(false);
        connect(m_btnDdProFront, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnDropDownProfileFrontBtnClick()));
    }
    m_btnDdProRear = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100bdc, 0x2af, 0x13f, 0x82, 0x41, 3);
    if (m_btnDdProRear) {
        m_btnDdProRear->SetVisibility(false);
        connect(m_btnDdProRear, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnDropDownProfileRearBtnClick()));
    }

    // Front climate profile dropdown
    IgdtTextItem* ddFrontHl = new IgdtTextItem(0x27d);
    ddFrontHl->SetText(0x1f68cu);
    AddChild(ddFrontHl);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100bec, 0x21f, 0x67, 0x102, 0xc, 0);
    CompositeItem* ddFrontCursor = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100bf8, 0x21d, 0x69, 0x106, 0x3e, 3);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100bf0, 0x224, 0xa3, 0xf8, 3, 0);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100bf4, 0x224, 0xde, 0xf8, 3, 0);

    VSelectButtonCtrl* pf1 = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100bed, 0x21d, 0x69, 0x106, 0x3e, 0);
    VSelectButtonCtrl* pf2 = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100bf1, 0x21d, 0xa4, 0x106, 0x3e, 0);
    VSelectButtonCtrl* pf3 = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100bf5, 0x21d, 0xdf, 0x106, 0x3e, 0);
    VSelectButtonCtrl* pfItems[3] = {pf1, pf2, pf3};
    const uint32_t pfTextIds[3] = {0x1f65fu, 0x1f66eu, 0x1f67du};
    const char* pfSlots[3] = {SLOT(OnProFrontDDItem1Click()), SLOT(OnProFrontDDItem2Click()), SLOT(OnProFrontDDItem3Click())};
    ItemContainer frontListItems;
    for (int i = 0; i < 3; ++i) {
        if (pfItems[i]) {
            pfItems[i]->SetCursor(ddFrontCursor);
            pfItems[i]->SetText(0, pfTextIds[i]);
            if (IgdtTextItem* t = pfItems[i]->GetTextItem(0)) {
                t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
            connect(pfItems[i], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, pfSlots[i]);
            frontListItems.push_back(pfItems[i]);
        }
    }
    StaticList* frontList = new StaticList(0x21d, 0x69, 0x106, 0xfa, frontListItems, 0, 0x40100be9, 0, 0x3e, -3);
    CompositeItem* frontDdBg = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100bea, 0x216, 0x2a, 0x114, 0xfa, 3);
    m_ddProFront = new VDropdownCtrl(3, frontList, 0x1000429, 0x40100be8, frontDdBg, 0);
    AddChild(m_ddProFront);
    m_ddProFront->SetDropDownVisibility(false);

    // Rear climate profile dropdown
    IgdtTextItem* ddRearHl = new IgdtTextItem(0x281);
    ddRearHl->SetText("Klimaprofil");
    AddChild(ddRearHl);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100bfe, 0x21f, 0x67, 0x102, 0xc, 0);
    CompositeItem* ddRearCursor = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100c0a, 0x21d, 0xc5, 0x106, 0x3e, 3);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100c02, 0x224, 0xff, 0xf8, 3, 0);
    ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100c06, 0x224, 0x13a, 0xf8, 3, 0);

    VSelectButtonCtrl* pr1 = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100bff, 0x21d, 0xc5, 0x106, 0x3e, 0);
    VSelectButtonCtrl* pr2 = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100c03, 0x21d, 0x100, 0x106, 0x3e, 0);
    VSelectButtonCtrl* pr3 = ControlCreator::CreateSelectButton(this, kScrClimateMain, 0x40100c07, 0x21d, 0x13b, 0x162, 0x3d, 0);
    VSelectButtonCtrl* prItems[3] = {pr1, pr2, pr3};
    const char* prLabels[3] = {"Low", "Medium", "Intensive"};
    const char* prSlots[3] = {SLOT(OnProRearDDItem1Click()), SLOT(OnProRearDDItem2Click()), SLOT(OnProRearDDItem3Click())};
    ItemContainer rearListItems;
    for (int i = 0; i < 3; ++i) {
        if (prItems[i]) {
            prItems[i]->SetCursor(ddRearCursor);
            prItems[i]->SetText(0, prLabels[i]);
            if (IgdtTextItem* t = prItems[i]->GetTextItem(0)) {
                t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            }
            connect(prItems[i], SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, prSlots[i]);
            rearListItems.push_back(prItems[i]);
        }
    }
    StaticList* rearList = new StaticList(0x21d, 0xc5, 0x106, 0x3e, rearListItems, 0, 0x40100bfb, 0, 0x3b, 0);
    CompositeItem* rearDdBg = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100bfc, 0x216, 0x86, 0x114, 0xfa, 3);
    m_ddProRear = new VDropdownCtrl(3, rearList, 0x1000430, 0x40100bfa, rearDdBg, 0);
    AddChild(m_ddProRear);
    m_ddProRear->SetDropDownVisibility(false);

    m_tempBg = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100b76, 0xe7, 0x2a, 0x71, 0x41, 3);
    m_coTempBg = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100b78, 0x1d5, 0x2a, 0x71, 0x41, 3);
    m_topModeBg = ControlCreator::CreateComposite(this, kScrClimateMain, 0x40100b88, -17, 0x2a, 0x82, 0x41, 3);
    if (m_tempBg) m_tempBg->SetVisibility(false);
    if (m_coTempBg) m_coTempBg->SetVisibility(false);
    if (m_topModeBg) m_topModeBg->SetVisibility(false);

    m_hideTimer.setSingleShot(true);
    connect(&m_hideTimer, SIGNAL(timeout()), this, SLOT(OnClimateTimeout()));
}

// 0x002722e4 VClimateMainPage::~VClimateMainPage
VClimateMainPage::~VClimateMainPage() {}

// 0x00276e18 VClimateMainPage::IsClimateBlocked
bool VClimateMainPage::IsClimateBlocked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(8, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return true;
    }
    if (!diag->AdaptationBit(8, 2) && car.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return true;
    }
    return false;
}

// 0x00277458 VClimateMainPage::IsParkheaterBlocked
bool VClimateMainPage::IsParkheaterBlocked() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const VDiagProxy* diag = VDiagProxy::Instance();
    if (car.vehicleSpeed != 0 && diag->AdaptationBit(9, 3)) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(10);
        return true;
    }
    if (!diag->AdaptationBit(9, 2) && car.speedDrivingLock) {
        VDisplayProxy::Instance()->ShowCarFsgOperatePop(4);
        return true;
    }
    return false;
}

// 0x00272a0c VClimateMainPage::ClosePushUp
void VClimateMainPage::ClosePushUp() {
    if (m_pushUp && m_pushUp->IsPushUpVisible()) {
        m_pushUp->SetPushUpVisible(false);
    }
}

// 0x00274c1c VClimateMainPage::ResetDisplayTimer
void VClimateMainPage::ResetDisplayTimer() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climDisplayMode == 3 || car.climDisplayMode == 4) {
        m_hideTimer.setInterval(5000);
        m_hideTimer.start();
    } else if (car.climDisplayMode == 2) {
        m_hideTimer.setInterval(5000);
        m_hideTimer.start();
        VDisplayProxy::Instance()->UpdateBacklight();
    }
}

// 0x00272e80 VClimateMainPage::SetArrowGroup
void VClimateMainPage::SetArrowGroup(VDynamicItem* item, bool active, bool warm, uint8_t distMode, bool visible) {
    if (!item) return;
    if (!visible) {
        item->SetVisibility(false);
        return;
    }
    if (distMode == 3) {
        item->SetDynIndex(m_arrowBase + (warm ? 3 : 1));
        item->SetVisibility(true);
    } else if (distMode == 1) {
        item->SetDynIndex(m_arrowBase + (warm ? 2 : 0));
        item->SetVisibility(true);
    } else if (active) {
        item->SetDynIndex(m_arrowBase + (warm ? 2 : 0));
        item->SetVisibility(true);
    } else {
        item->SetVisibility(false);
    }
}

// 0x00273ea8 VClimateMainPage::UpdateTemperatureAndArrows
void VClimateMainPage::UpdateTemperatureAndArrows() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    bool leftWarm = false, rightWarm = false, rearWarm = false;
    FormatZoneTemp(car.climTempLeft, m_pDriverTemp, false, 0, &leftWarm);
    FormatZoneTemp(car.climTempRight, m_pCoDriverTemp, false, 0, &rightWarm);
    FormatZoneTemp(car.climTempRear, m_rearTempText, true, &m_rearTemp, &rearWarm);
    m_rearUnit = car.climTempRear[2];

    const bool climOn = (car.climMaster == 0);
    if (m_pDriverTemp) m_pDriverTemp->SetVisibility(climOn);
    if (m_pCoDriverTemp) m_pCoDriverTemp->SetVisibility(climOn);
    if (m_tempBg) m_tempBg->SetVisibility(climOn);
    if (m_coTempBg) m_coTempBg->SetVisibility(climOn);

    const bool showRear = climOn && m_isExport && (car.climFuncRearLock != 0);
    if (m_rearTempText) m_rearTempText->SetVisibility(showRear);
    if (m_rearTempBg) m_rearTempBg->SetVisibility(showRear);

    const bool autoMode = climOn && (car.climZoneLeft[3] == 3);
    if (m_pClimateMode) {
        m_pClimateMode->SetVisibility(autoMode);
        if (autoMode) m_pClimateMode->SetDynIndex(0);
    }
    if (m_topModeBg) m_topModeBg->SetVisibility(autoMode);

    const uint8_t dL = car.climZoneLeft[3];
    const uint8_t dR = car.climZoneRight[3];
    SetArrowGroup(m_pArrowTop, car.climZoneLeft[0] != 0, leftWarm, dL, climOn);
    SetArrowGroup(m_pArrowCoTop, car.climZoneRight[0] != 0, rightWarm, dR, climOn);
    SetArrowGroup(m_pArrowMid, car.climZoneLeft[1] != 0, leftWarm, dL, climOn);
    SetArrowGroup(m_pArrowCoMid, car.climZoneRight[1] != 0, rightWarm, dR, climOn);
    SetArrowGroup(m_pArrowBottom, car.climZoneLeft[2] != 0, leftWarm, dL, climOn);
    SetArrowGroup(m_pArrowCoBottom, car.climZoneRight[2] != 0, rightWarm, dR, climOn);
    SetArrowGroup(m_pArrowRearMid, car.climZoneLeft[1] != 0, rearWarm, dL, showRear);
    SetArrowGroup(m_pArrowCoRearMid, car.climZoneRight[1] != 0, rearWarm, dR, showRear);
    SetArrowGroup(m_pArrowRearBottom, car.climZoneLeft[2] != 0, rearWarm, dL, showRear);
    SetArrowGroup(m_pArrowCoRearBottom, car.climZoneRight[2] != 0, rearWarm, dR, showRear);
}

// 0x00272a8c VClimateMainPage::UpdateFrontProfileDropdown
void VClimateMainPage::UpdateFrontProfileDropdown() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (!m_isExport) return;
    const bool showProfile = (car.climMaster == 0) && (car.fsg[0x3f].status != 0);
    if (m_btnDdProFront) m_btnDdProFront->SetVisibility(showProfile);
    if (!showProfile) {
        if (m_ddProFront && m_ddProFront->IsVisible()) {
            m_ddProFront->SetDropDownVisibility(false);
        }
        return;
    }
    if (car.climProfile < 3) {
        if (m_btnDdProFront) m_btnDdProFront->SetSelectIndex(car.climProfile);
        if (m_ddProFront) m_ddProFront->SetActive(car.climProfile);
    }
}

// 0x0027561c VClimateMainPage::UpdateControlBar
void VClimateMainPage::UpdateControlBar() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool climOff = (car.climMaster != 0);

    if (m_btnOff) { m_btnOff->SetState(0); m_btnOff->SetSelectIndex(climOff ? 1 : 0); }
    if (m_btnOffSingle) { m_btnOffSingle->SetState(0); m_btnOffSingle->SetSelectIndex(climOff ? 1 : 0); }
    if (m_btnSync) {
        m_btnSync->SetState(0);
        m_btnSync->SetSelectIndex((!climOff && car.climSync != 0) ? 1 : 0);
    }
    if (m_btnRear) {
        m_btnRear->SetState(0);
        m_btnRear->SetSelectIndex(car.climRearLock == 1 ? 0 : 1);
    }
    if (m_isExport && m_btnParkheater) {
        m_btnParkheater->SetState(0);
        m_btnParkheater->SetSelectIndex(car.climParkActive != 0 ? 1 : 0);
    }
    if (m_btnWindowHeater) {
        m_btnWindowHeater->SetState(0);
        m_btnWindowHeater->SetSelectIndex(car.climWinHeater != 0 ? 1 : 0);
    }
    if (m_isExport && m_puWindow) {
        m_puWindow->SetState(0);
        m_puWindow->SetSelectIndex(car.climWinHeater != 0 ? 1 : 0);
    }
    if (m_btnSteerWheel) {
        m_btnSteerWheel->SetState(0);
        m_btnSteerWheel->SetSelectIndex(car.climSwHeater[0] != 0 ? 1 : 0);
    }
    if (m_isExport && m_puSteering) {
        m_puSteering->SetState(0);
        m_puSteering->SetSelectIndex(car.climSwHeater[0] != 0 ? 1 : 0);
    }
    if (m_btnPureAir && m_btnPureAir->IsVisible()) {
        m_btnPureAir->SetSelectIndex(car.climPureAirProgress ? 1 : 0);
    }

    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const bool hasSteerSetup = (car.fsg[0x3a].status != 0) && car.climCfgFlags[0];
    const bool showSetup = (car.fsg[0x3e].status != 0) || (car.fsg[0x3d].status != 0) ||
                           (car.fsg[0x3b].status != 0) || (car.fsg[0x3c].status != 0) ||
                           (region >= 2 && hasSteerSetup);

    uint8_t mask = showSetup ? 1u : 0u;
    if (car.climFuncMaster != 0) {
        mask |= 0x80u;
        const int st = car.climFuncMaster == 2 ? 0 : 2;
        if (m_btnOff) m_btnOff->SetState(st);
        if (m_btnOffSingle) m_btnOffSingle->SetState(st);
    }
    if (car.climFuncPureAir != 0) { // +0x678 -> SYNC
        mask |= 0x40u;
        if (m_btnSync) m_btnSync->SetState(car.climFuncPureAir == 2 ? 0 : 2);
    }
    if (car.climFuncSync != 0) { // +0x67c -> REAR
        mask |= 0x20u;
        if (m_btnRear) m_btnRear->SetState((car.climFuncSync == 2 || m_isExport) ? 0 : 2);
    }
    if (car.climFuncRearTemp != 0) { // +0x684 -> PUREAIR
        mask |= 0x10u;
        if (m_btnPureAir) m_btnPureAir->SetState(car.climFuncRearTemp == 2 ? 0 : 2);
    }
    if (car.climFuncSetup != 0) { // +0x688 -> PARKHEATER
        mask |= 0x08u;
        if (m_btnParkheater) m_btnParkheater->SetState((car.climFuncSetup == 2 || m_isExport) ? 0 : 2);
    }
    if (car.climFuncWinHeater != 0) {
        mask |= 0x04u;
        if (m_btnWindowHeater) m_btnWindowHeater->SetState((car.climFuncWinHeater == 2 || m_isExport) ? 0 : 2);
    }
    if (car.climFuncSwHeater != 0) {
        mask |= 0x02u;
        if (m_btnSteerWheel) m_btnSteerWheel->SetState((car.climFuncSwHeater == 2 || m_isExport) ? 0 : 2);
    }

    IgdtButton* allBtns[10] = {
        m_btnOff, m_btnOffSingle, m_btnSync, m_btnRear, m_btnPureAir,
        m_btnHeater, m_btnParkheater, m_btnWindowHeater, m_btnSteerWheel, m_btnSetup
    };
    for (int i = 0; i < 10; ++i) {
        if (allBtns[i]) allBtns[i]->SetVisibility(false);
    }

    IgdtButton* slotBtns[7] = {
        m_btnOff, m_btnSync, m_btnRear, m_btnPureAir,
        m_btnParkheater, m_btnWindowHeater, m_btnSteerWheel
    };
    IgdtButton* shown[7] = {0};
    int count = 0;
    const int startIdx = m_isExport ? 0 : 4;
    for (int i = startIdx; i < 7; ++i) {
        const uint8_t bit = static_cast<uint8_t>(0x80u >> i);
        if ((mask & bit) != 0 && slotBtns[i]) {
            slotBtns[i]->SetVisibility(true);
            shown[count++] = slotBtns[i];
        }
    }
    if (mask == 0x80u && m_btnOffSingle) {
        m_btnOffSingle->SetVisibility(true);
        if (m_btnOff) m_btnOff->SetVisibility(false);
        shown[0] = m_btnOffSingle;
        count = 1;
    }
    if (count == 7) {
        if (m_btnWindowHeater) m_btnWindowHeater->SetVisibility(false);
        if (m_btnSteerWheel) m_btnSteerWheel->SetVisibility(false);
        if (m_btnHeater) m_btnHeater->SetVisibility(true);
        shown[5] = m_btnHeater;
        shown[6] = 0;
        count = 6;
    } else {
        ClosePushUp();
    }

    // 0x002720c0 SetButtonShow: position visible buttons left-to-right.
    int x = 0;
    for (int i = 0; i < count && count < 7; ++i) {
        const int w = kControlBarWidths[count][i == 0 ? 0 : 1];
        if (shown[i]) {
            shown[i]->SetX(x);
            shown[i]->SetSize(w, 0x54);
            shown[i]->SetTouchArea(x, 0x18c, w, 0x54);
        }
        x += w;
    }
    if ((mask & 1u) != 0 && m_btnSetup && count < 7) {
        m_btnSetup->SetVisibility(true);
        m_btnSetup->SetTouchArea(x, 0x18c, kControlBarWidths[count][2], 0x54);
    }
}

// 0x0027641c VClimateMainPage::UpdateAllData
void VClimateMainPage::UpdateAllData() {
    const int sprite = (m_carModel >= 2 && m_carModel < 27) ? kCarSprites[m_carModel - 2] : 0;
    hmi_wrapper_igdt_set_state(0x3000647, sprite);
    UpdateTemperatureAndArrows();
    UpdateControlBar();
    ClosePushUp();
    if (m_isExport) UpdateFrontProfileDropdown();
}

// 0x00276544 VClimateMainPage::Start
void VClimateMainPage::Start() {
    VBAPProxy::Instance()->SetClimatePopupShown(true);
    VBAPProxy::Instance()->UpdateClimateFunctions();
    UpdateAllData();
    ResetDisplayTimer();
    VBasePage::Start();
}

void VClimateMainPage::Stop() {
    m_hideTimer.stop();
    VBAPProxy::Instance()->SetClimatePopupShown(false);
    VBasePage::Stop();
}

// 0x00272a44 VClimateMainPage::Pause
void VClimateMainPage::Pause() {
    VBasePage::Pause();
    if (VPageManager::Instance()->IsPopupAboveTop()) return;
    if (!VPageManager::Instance()->FindPage(0x6c)) {
        ClosePushUp();
        VDisplayProxy::Instance()->RemovePage(kScrClimateMain);
    }
}

// 0x00276460 VClimateMainPage::Resume
void VClimateMainPage::Resume() {
    VBasePage::Resume();
    UpdateAllData();
    if (m_btnPureAir && m_btnPureAir->IsVisible()) {
        m_btnPureAir->SetSelectIndex(VBAPProxy::Instance()->GetCarStatus().climPureAirProgress ? 1 : 0);
    }
}

// 0x00277098 VClimateMainPage::OnOFFButtonClick
void VClimateMainPage::OnOFFButtonClick() {
    if (IsClimateBlocked()) return;
    ClosePushUp();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climFuncMaster != 2) return;
    VBAPProxy::Instance()->OnSetBAPClimateOFF(car.climMaster == 0 ? 1 : 0);
}

// 0x00277044 VClimateMainPage::OnSyncButtonClick
void VClimateMainPage::OnSyncButtonClick() {
    if (IsClimateBlocked()) return;
    ClosePushUp();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climMaster != 0 || car.climFuncPureAir != 2) return;
    VBAPProxy::Instance()->OnSetBAPClimateSYNC(car.climSync == 0 ? 1 : 0);
}

// 0x00276fd8 VClimateMainPage::OnRearLockButtonClick
void VClimateMainPage::OnRearLockButtonClick() {
    if (IsClimateBlocked()) return;
    ClosePushUp();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climFuncSync == 2) {
        VBAPProxy::Instance()->OnSetBAPClimateRearLock(car.climRearLock != 1 ? 1 : 0);
    } else if (car.climFuncSync == 1 && m_isExport) {
        VDisplayProxy::Instance()->ShowPopPage(0xa2);
    }
}

// 0x00276f94 VClimateMainPage::OnPureAirButtonClick
void VClimateMainPage::OnPureAirButtonClick() {
    if (IsClimateBlocked()) return;
    ClosePushUp();
    if (VBAPProxy::Instance()->GetCarStatus().climFuncRearTemp == 2) {
        VDisplayProxy::Instance()->PushPage(0x1e);
    }
}

// 0x002728b0 VClimateMainPage::OnHeaterButtonClick
void VClimateMainPage::OnHeaterButtonClick() {
    if (m_pushUp) m_pushUp->SetPushUpVisible(!m_pushUp->IsPushUpVisible());
}

// 0x002774cc VClimateMainPage::OnParkHeaterClick
void VClimateMainPage::OnParkHeaterClick() {
    if (IsParkheaterBlocked()) return;
    ClosePushUp();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climFuncSetup == 2) {
        VDisplayProxy::Instance()->PushPage(0x21);
        VCarSetupData::Instance()->SetCursorShowFlag(true);
    } else if (car.climFuncSetup == 1 && m_isExport) {
        VDisplayProxy::Instance()->ShowPopPage(0xa2);
    }
}

// 0x002770e0 VClimateMainPage::OnSetupClick
void VClimateMainPage::OnSetupClick() {
    if (IsClimateBlocked()) return;
    ClosePushUp();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    const bool hasSteer = car.fsg[0x3a].status == 2 && car.climCfgFlags[0];
    const bool anyAvail = car.fsg[0x3e].status == 2 || car.fsg[0x3d].status == 2 ||
                          car.fsg[0x3b].status == 2 || hasSteer;
    if (!anyAvail) {
        if (m_isExport) VDisplayProxy::Instance()->ShowPopPage(0xa3);
        else VDisplayProxy::Instance()->PushPage(0xa3);
        return;
    }
    VDisplayProxy::Instance()->PushPage(0x20);
}

// 0x00277238 VClimateMainPage::OnWindowHeaterClick
void VClimateMainPage::OnWindowHeaterClick() {
    if (IsClimateBlocked()) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climFuncWinHeater == 2) {
        VBAPProxy::Instance()->OnSetBAPWindowHeaterOnOff(car.climWinHeater == 1 ? 0 : 1);
    } else if (car.climFuncWinHeater == 1 && m_isExport) {
        VDisplayProxy::Instance()->ShowPopPage(0xa2);
    }
}

// 0x00277198 VClimateMainPage::OnSteerHeaterClick
void VClimateMainPage::OnSteerHeaterClick() {
    if (IsClimateBlocked()) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climFuncSwHeater == 2) {
        VBAPProxy::Instance()->OnSetBAPClimateSteeringWheelHeater(car.climSwHeater[0] == 1 ? 0 : 1);
    } else if (car.climFuncSwHeater == 1 && m_isExport) {
        VDisplayProxy::Instance()->ShowPopPage(0xa2);
    }
}

// 0x002772a8 VClimateMainPage::OnWindowPushButtonClick
void VClimateMainPage::OnWindowPushButtonClick() {
    OnWindowHeaterClick();
    if (m_pushUp) m_pushUp->SetPushUpVisible(false);
}

// 0x00277208 VClimateMainPage::OnSteeringPushButtonClick
void VClimateMainPage::OnSteeringPushButtonClick() {
    OnSteerHeaterClick();
    if (m_pushUp) m_pushUp->SetPushUpVisible(false);
}

void VClimateMainPage::OnRearTemDecreaseBtnClick() {
    if (m_rearUnit != 0 && m_rearUnit != 1) return;
    uint16_t next = m_rearTemp;
    if (m_rearUnit == 0) {
        next = (next > 1050) ? static_cast<uint16_t>(((next - 50) / 10) * 10) : 1000;
    } else {
        next = (next > 5050) ? static_cast<uint16_t>(((next - 50) / 25) * 25) : 5000;
    }
    m_rearTemp = next;
    VBAPProxy::Instance()->OnSetBAPClimateRearTemperature(m_rearTemp, m_rearUnit);
}

// 0x002727c4 VClimateMainPage::OnRearTemIncreaseBtnClick
void VClimateMainPage::OnRearTemIncreaseBtnClick() {
    if (m_rearUnit != 0 && m_rearUnit != 1) return;
    uint16_t next = m_rearTemp;
    if (m_rearUnit == 0) {
        next = (next < 0xdad) ? static_cast<uint16_t>(((next + 50) / 10) * 10) : 0xdde;
    } else {
        next = (next < 0x2617) ? static_cast<uint16_t>(((next + 50) / 25) * 25) : 0x25e4;
    }
    m_rearTemp = next;
    VBAPProxy::Instance()->OnSetBAPClimateRearTemperature(m_rearTemp, m_rearUnit);
}

// 0x002772d8 VClimateMainPage::OnDropDownProfileFrontBtnClick
void VClimateMainPage::OnDropDownProfileFrontBtnClick() {
    if (IsClimateBlocked() || !m_ddProFront) return;
    const bool vis = m_ddProFront->IsVisible();
    m_ddProFront->SetDropDownVisibility(!vis);
}

// 0x002728e8 VClimateMainPage::OnDropDownProfileRearBtnClick
void VClimateMainPage::OnDropDownProfileRearBtnClick() {
    if (!m_ddProRear) return;
    m_ddProRear->ShowDropDown(!m_ddProRear->IsVisible(), 0, true);
}

// 0x00276f40 VClimateMainPage::OnProFrontDDItem1Click
void VClimateMainPage::OnProFrontDDItem1Click() {
    if (IsClimateBlocked()) return;
    if (m_btnDdProFront) m_btnDdProFront->SetSelectIndex(0);
    if (m_ddProFront) { m_ddProFront->SetActive(0); m_ddProFront->SetDropDownVisibility(false); }
    VBAPProxy::Instance()->OnSetBAPClimateACSetup(0);
}

// 0x00276ee8 VClimateMainPage::OnProFrontDDItem2Click
void VClimateMainPage::OnProFrontDDItem2Click() {
    if (IsClimateBlocked()) return;
    if (m_btnDdProFront) m_btnDdProFront->SetSelectIndex(1);
    if (m_ddProFront) { m_ddProFront->SetActive(1); m_ddProFront->SetDropDownVisibility(false); }
    VBAPProxy::Instance()->OnSetBAPClimateACSetup(1);
}

// 0x00276e90 VClimateMainPage::OnProFrontDDItem3Click
void VClimateMainPage::OnProFrontDDItem3Click() {
    if (IsClimateBlocked()) return;
    if (m_btnDdProFront) m_btnDdProFront->SetSelectIndex(2);
    if (m_ddProFront) { m_ddProFront->SetActive(2); m_ddProFront->SetDropDownVisibility(false); }
    VBAPProxy::Instance()->OnSetBAPClimateACSetup(2);
}

void VClimateMainPage::OnProRearDDItem1Click() { if (m_ddProRear) m_ddProRear->SetDropDownVisibility(false); }
void VClimateMainPage::OnProRearDDItem2Click() { if (m_ddProRear) m_ddProRear->SetDropDownVisibility(false); }
void VClimateMainPage::OnProRearDDItem3Click() { if (m_ddProRear) m_ddProRear->SetDropDownVisibility(false); }

// 0x00277608 VClimateMainPage::OnClimateTimeout
void VClimateMainPage::OnClimateTimeout() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.climDisplayMode == 3) {
        VDisplayProxy::Instance()->RemovePage(kScrClimateMain);
        return;
    }
    if (car.climDisplayMode == 4) {
        if (!VPageManager::Instance()->FindPage(0xa5)) {
            VPowerProxy::Instance()->SetBacklightOnOFF(0);
        }
        VDisplayProxy::Instance()->RemovePage(kScrClimateMain);
    }
}

// 0x00272b6c VClimateMainPage::IgdtTouchScreenHandler
bool VClimateMainPage::IgdtTouchScreenHandler(uint32_t touch_id, IgdtTouchEvent* ev) {
    ResetDisplayTimer();
    return VBasePage::IgdtTouchScreenHandler(touch_id, ev);
}

// 0x002765c8 VClimateMainPage::OnReceiveMsg
void VClimateMainPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap) {
        if (msg.grp == 0xa2 && msg.sub == 0) {
            VBAPProxy::Instance()->UpdateClimateFunctions();
        } else if (msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2) {
            const uint8_t sel = msg.data[0];
            if (sel == 0x0a) {
                UpdateFrontProfileDropdown();
                UpdateControlBar();
                ResetDisplayTimer();
            } else if (sel == 0x27 && m_isExport) {
                UpdateFrontProfileDropdown();
                ResetDisplayTimer();
            } else if (sel == 0x2b || sel == 0x40 || sel == 0x30 || sel == 0x3f ||
                       sel == 0x61 || sel == 0x9e || sel == 0xa5) {
                UpdateControlBar();
                ResetDisplayTimer();
            } else if (sel == 0x3b || sel == 0x3c || sel == 0x3d || sel == 0x3e || sel == 0x9f) {
                UpdateTemperatureAndArrows();
                ResetDisplayTimer();
            } else if (sel == 0x5c) {
                UpdateTemperatureAndArrows();
                UpdateControlBar();
                if (m_isExport) UpdateFrontProfileDropdown();
                ResetDisplayTimer();
            } else if (sel == 0x76) {
                if (m_btnPureAir) {
                    m_btnPureAir->SetSelectIndex(VBAPProxy::Instance()->GetCarStatus().climPureAirProgress ? 1 : 0);
                }
            }
        }
    }
    VBasePage::OnReceiveMsg(msg);
}

// 0x00272c80 VClimateMainPage::IgdtKeyHandler
unsigned VClimateMainPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = static_cast<uint8_t>(ev->code >> 8);
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    VBasePage* page = VPageManager::Instance()->FindPage(kScrClimateMain);
    if (key == 7) {
        if ((region == 1 || region == 2) && page) page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(7) ? 1u : 0u;
    }
    if (key == 8) {
        if ((region == 1 || region == 2) && page) page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(8) ? 1u : 0u;
    }
    if (key == 6) {
        if ((region == 1 || region == 2) && page) page->RREPushHandler(ev->code & 0x0f);
        return hmi_wrapper_igdt_release_key(6) ? 1u : 0u;
    }
    if (key == 1 && (ev->code & 0x0f) == 9) {
        return hmi_wrapper_igdt_release_key(1) ? 1u : 0u;
    }
    return 0;
}
