// Stock source: display/page/popup/vcar_fpa.cpp
#include "display/page/popup/vcar_fpa.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vfpabtnctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::VFPABtnCtrl;

namespace {

const uint8_t kScreen = 0x9f;

} // namespace

// 0x00299944 hmi_popup_car_fpa_event_handler
unsigned VCarFpaPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint16_t key = ev->code >> 8;
    const uint16_t act = ev->code & 0x0f;
    const bool match_key = (key == 1 || key == 2 || key == 4 || key == 5 || key == 10 ||
                            (key == 3 && VPowerProxy::Instance()->GetPlatformType() == 2));
    if (match_key && (act == 4 || act == 6 || act == 8 || act == 10)) {
        VBAPProxy::Instance()->CloseFpaPopup();
    }
    return VDisplayProxy::Instance()->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x002999c4 VCarFpaPage::VCarFpaPage
VCarFpaPage::VCarFpaPage()
    : m_closeBtn(0),
      m_btnEco(0),
      m_btnSport(0),
      m_btnComfort(0),
      m_btnOffroad(0),
      m_btnNormal(0),
      m_btnRace(0),
      m_btnIndividual(0),
      m_btnClose(0),
      m_btnSetup(0),
      m_btnHeadSetup(0),
      m_timerDisplay(0),
      m_timerSelect(0) {
    uint32_t color = 0xffe6be00u;
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if (region == 2) {
        color = VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xffd88000u : 0xff1e5affu;
    }
    hmi_wrapper_igdt_set_color(0x421050d4, color);
    hmi_wrapper_igdt_set_color(0x421050d5, color);
    hmi_wrapper_igdt_set_color(0x421050d6, color);

    if (CompositeItem* bg = ControlCreator::CreateComposite(this, kScreen, 0x401022d3, 0, 0, 0x371, 0x157, 3)) {
        bg->SetRelX(-40);
    }
    IgdtTextItem* headline = new IgdtTextItem(0x8a4);
    headline->SetText(0x423au);
    AddChild(headline);

    m_closeBtn = ControlCreator::CreateButton(this, kScreen, 0x401022d4, 0x2b2, 1, 0x3d, 0x3d, 1);
    if (m_closeBtn) {
        connect(m_closeBtn, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCloseClicked()));
    }
    if (CompositeItem* ctx = ControlCreator::CreateComposite(this, kScreen, 0x401022e0, 0, 0x3d, 0x2e4, 0x0c, 1)) {
        ctx->SetRelX(0x1e);
    }

    IgdtTextItem* t1 = new IgdtTextItem(0x35, 0xbd, 0x5f, 0x1b, 0x8a6, 0, 0, 0, 0, 0x451008a0, 0x401022e5, 0x401022e5);
    m_btnEco = new VFPABtnCtrl(0x15, 0x57, 0x9f, 0x9f, 0x1000c18, 0x401022e2, 0x1000c19, 0x30013af, t1, 0x401022e1);
    AddChild(t1);
    m_btnEco->SetBtnText(0x33e8u);
    connect(m_btnEco, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnEcoClicked()));
    AddChild(m_btnEco);

    IgdtTextItem* t2 = new IgdtTextItem(0xad, 0xbd, 0x5f, 0x1b, 0x8a7, 0, 0, 0, 0, 0x451008a1, 0x401022ea, 0x401022ea);
    m_btnComfort = new VFPABtnCtrl(0x8d, 0x57, 0x9f, 0x9f, 0x1000c1a, 0x401022e7, 0x1000c1b, 0x30013b0, t2, 0x401022e6);
    AddChild(t2);
    m_btnComfort->SetBtnText(0x3381u);
    connect(m_btnComfort, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnComfortClicked()));
    AddChild(m_btnComfort);

    IgdtTextItem* t3 = new IgdtTextItem(0x125, 0xbd, 0x5f, 0x1b, 0x8a8, 0, 0, 0, 0, 0x451008a2, 0x401022ef, 0x401022ef);
    m_btnNormal = new VFPABtnCtrl(0x105, 0x57, 0x9f, 0x9f, 0x1000c1c, 0x401022ec, 0x1000c1d, 0x30013b1, t3, 0x401022eb);
    AddChild(t3);
    m_btnNormal->SetBtnText(0x3390u);
    connect(m_btnNormal, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnNormalClicked()));
    AddChild(m_btnNormal);

    IgdtTextItem* t4 = new IgdtTextItem(0x19d, 0xbd, 0x5f, 0x1b, 0x8a9, 0, 0, 0, 0, 0x451008a3, 0x401022f4, 0x401022f4);
    m_btnSport = new VFPABtnCtrl(0x17d, 0x57, 0x9f, 0x9f, 0x1000c1e, 0x401022f1, 0x1000c1f, 0x30013b2, t4, 0x401022f0);
    AddChild(t4);
    m_btnSport->SetBtnText(0x339fu);
    connect(m_btnSport, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnSportClicked()));
    AddChild(m_btnSport);

    IgdtTextItem* t5 = new IgdtTextItem(0x215, 0xbd, 0x5f, 0x1b, 0x8aa, 0, 0, 0, 0, 0x451008a4, 0x401022f9, 0x401022f9);
    m_btnRace = new VFPABtnCtrl(0x1f5, 0x57, 0x9f, 0x9f, 0x1000c20, 0x401022f6, 0x1000c21, 0x30013b3, t5, 0x401022f5);
    AddChild(t5);
    m_btnRace->SetBtnText(0x33d1u);
    connect(m_btnRace, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnRaceClicked()));
    AddChild(m_btnRace);

    IgdtTextItem* t6 = new IgdtTextItem(0x28d, 0xbd, 0x5f, 0x1b, 0x8ab, 0, 0, 0, 0, 0x451008a5, 0x401022fe, 0x401022fe);
    m_btnOffroad = new VFPABtnCtrl(0x26d, 0x57, 0x9f, 0x9f, 0x1000c22, 0x401022fb, 0x1000c23, 0x30013b4, t6, 0x401022fa);
    AddChild(t6);
    m_btnOffroad->SetBtnText(0x33aeu);
    connect(m_btnOffroad, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOffroadClicked()));
    AddChild(m_btnOffroad);

    IgdtTextItem* t7 = new IgdtTextItem(0x35, 0xbd, 0x5f, 0x1b, 0x8ac, 0, 0, 0, 0, 0x451008a6, 0x40102303, 0x40102303);
    m_btnIndividual = new VFPABtnCtrl(0x15, 0xcf, 0x9f, 0x9f, 0x1000c24, 0x40102300, 0x1000c25, 0x30013b5, t7, 0x401022ff);
    AddChild(t7);
    m_btnIndividual->SetBtnText(0x33f7u);
    m_btnIndividual->SetTextColors(0xff1a1a1au, 0x66666666u);
    connect(m_btnIndividual, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnIndividualClicked()));
    AddChild(m_btnIndividual);

    m_btnClose = ControlCreator::CreateButton(kScreen, 0x4010230a, 0x1e, 400, 0x8a, 0x47, 1);
    if (m_btnClose) {
        if (!m_btnClose->GetTextItemCount()) m_btnClose->AddTextItem(new IgdtTextItem(0x8ae));
        m_btnClose->SetVisibility(false);
        m_btnClose->SetRelY(0x17c);
        if (IgdtTextItem* t = m_btnClose->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        m_btnClose->SetTextColor(0xff1a1a1au, 0x66666666u);
        m_btnClose->SetText(0, "Close");
        connect(m_btnClose, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnAddCloseClicked()));
        AddChild(m_btnClose);
    }

    m_btnSetup = ControlCreator::CreateButton(kScreen, 0x40102304, 0x280, 400, 0x8a, 0x47, 1);
    if (m_btnSetup) {
        if (!m_btnSetup->GetTextItemCount()) m_btnSetup->AddTextItem(new IgdtTextItem(0x8ad));
        m_btnSetup->SetVisibility(false);
        m_btnSetup->SetX(0x278);
        m_btnSetup->SetRelY(0x17c);
        if (IgdtTextItem* t = m_btnSetup->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        m_btnSetup->SetTextColor(0xff1a1a1au, 0x66666666u);
        m_btnSetup->SetText(0, "Setup");
        connect(m_btnSetup, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnAddSetupClicked()));
        AddChild(m_btnSetup);
    }

    m_btnHeadSetup = ControlCreator::CreateButton(kScreen, 0x401022da, 0x1b8, 1, 0xfa, 0x3d, 1);
    if (m_btnHeadSetup) {
        if (!m_btnHeadSetup->GetTextItemCount()) m_btnHeadSetup->AddTextItem(new IgdtTextItem(0x8a5));
        m_btnHeadSetup->SetVisibility(false);
        if (IgdtTextItem* t = m_btnHeadSetup->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        m_btnHeadSetup->SetText(0, 0x15cb6u);
        connect(m_btnHeadSetup, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnAddSetupClicked()));
        AddChild(m_btnHeadSetup);
    }

    if (region == 0) {
        if (m_btnIndividual) m_btnIndividual->SetVisibility(false);
    } else if (region == 1 || region == 2) {
        if (m_btnRace) m_btnRace->SetVisibility(false);
        if (m_btnOffroad) {
            m_btnOffroad->SetX(0x1f5);
            m_btnOffroad->SetY(0x57);
        }
        if (m_btnIndividual) {
            m_btnIndividual->SetX(0x26d);
            m_btnIndividual->SetY(0x57);
        }
    }

    connect(&m_timerDisplay, SIGNAL(timeout()), this, SLOT(OnDisplayTimeout()));
    connect(&m_timerSelect, SIGNAL(timeout()), this, SLOT(OnDisplayTimeout()));
}

// 0x0029b0f8 VCarFpaPage::~VCarFpaPage
VCarFpaPage::~VCarFpaPage() {}

// Stock 0x0029be50 (no decompile export): VCarFpaPage::Start.
void VCarFpaPage::Start() {
    SetActive(true);
    m_timerDisplay.start(10000);
    SetProfileLayout();
    UpdateProfile();
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// 0x0029b1b0 VCarFpaPage::End
void VCarFpaPage::Stop() {
    VBasePage::Stop();
    if (m_timerDisplay.isActive()) m_timerDisplay.stop();
    if (m_timerSelect.isActive()) m_timerSelect.stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0029b1f4 VCarFpaPage::PushBack
void VCarFpaPage::Pause() {
    VBasePage::Pause();
    if (m_timerDisplay.isActive()) m_timerDisplay.stop();
}

// 0x0029b218 VCarFpaPage::PopFront
void VCarFpaPage::Resume() {
    VBasePage::Resume();
    if (!m_timerDisplay.isActive()) m_timerDisplay.start(10000);
}

// 0x0029b240 VCarFpaPage::UpdateProfile
void VCarFpaPage::UpdateProfile() {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (region != 1 && region != 2) {
        VFPABtnCtrl* btns[6] = {m_btnEco, m_btnComfort, m_btnNormal, m_btnSport, m_btnRace, m_btnOffroad};
        for (int i = 0; i < 6; ++i) {
            if (btns[i]) btns[i]->SetActiveStatus(false);
        }
        switch (car.drivingProfile) {
        case 1: if (m_btnComfort) m_btnComfort->SetActiveStatus(true); break;
        case 2: if (m_btnNormal) m_btnNormal->SetActiveStatus(true); break;
        case 3: if (m_btnSport) m_btnSport->SetActiveStatus(true); break;
        case 4: if (m_btnOffroad) m_btnOffroad->SetActiveStatus(true); break;
        case 5: if (m_btnEco) m_btnEco->SetActiveStatus(true); break;
        case 6: if (m_btnRace) m_btnRace->SetActiveStatus(true); break;
        default: break;
        }
        return;
    }

    VFPABtnCtrl* btns[7] = {m_btnEco, m_btnComfort, m_btnNormal, m_btnSport, m_btnRace, m_btnOffroad, m_btnIndividual};
    for (int i = 0; i < 7; ++i) {
        if (btns[i]) btns[i]->SetActiveStatus(false);
    }
    if (m_btnHeadSetup) m_btnHeadSetup->SetVisibility(false);
    switch (car.drivingProfile) {
    case 1: if (m_btnComfort) m_btnComfort->SetActiveStatus(true); break;
    case 2: if (m_btnNormal) m_btnNormal->SetActiveStatus(true); break;
    case 3: if (m_btnSport) m_btnSport->SetActiveStatus(true); break;
    case 4: if (m_btnOffroad) m_btnOffroad->SetActiveStatus(true); break;
    case 5: if (m_btnEco) m_btnEco->SetActiveStatus(true); break;
    case 6: if (m_btnRace) m_btnRace->SetActiveStatus(true); break;
    case 7:
        if (car.fpaProfiles[6] && m_btnHeadSetup) m_btnHeadSetup->SetVisibility(true);
        if (m_btnIndividual) m_btnIndividual->SetActiveStatus(true);
        break;
    default:
        break;
    }
}

// 0x0029b718 VCarFpaPage::SetBtnShow
void VCarFpaPage::SetBtnShow(unsigned count, VFPABtnCtrl** btns) {
    static const int32_t kPos2[2] = {0xeb, 0x195};
    static const int32_t kPos3[3] = {0x96, 0x140, 0x1ea};
    static const int32_t kPos4[4] = {0x5a, 0xf0, 0x186, 0x21c};
    static const int32_t kPos5[5] = {0x28, 0xb4, 0x140, 0x1cc, 600};
    static const int32_t kPos6[6] = {0x15, 0x8d, 0x105, 0x17d, 0x1f5, 0x26d};
    const int32_t* pos = 0;
    switch (count) {
    case 2: pos = kPos2; break;
    case 3: pos = kPos3; break;
    case 4: pos = kPos4; break;
    case 5: pos = kPos5; break;
    case 6: pos = kPos6; break;
    default: return;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (btns[i]) btns[i]->SetRelX(pos[i]);
    }
}

// 0x0029b9f4 VCarFpaPage::SetProfileLayout
void VCarFpaPage::SetProfileLayout() {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (region != 1 && region != 2) {
        VFPABtnCtrl* all[6] = {m_btnEco, m_btnComfort, m_btnNormal, m_btnSport, m_btnRace, m_btnOffroad};
        const bool avail[6] = {
            car.fpaProfiles[3], car.fpaProfiles[0], car.fpaProfiles[1],
            car.fpaProfiles[2], car.fpaProfiles[4], car.fpaProfiles[5]
        };
        VFPABtnCtrl* shown[6] = {0};
        for (int i = 0; i < 6; ++i) {
            if (all[i]) all[i]->SetVisibility(false);
        }
        unsigned n = 0;
        for (int i = 0; i < 6; ++i) {
            if (avail[i] && all[i]) {
                all[i]->SetVisibility(true);
                shown[n++] = all[i];
            }
        }
        SetBtnShow(n, shown);
        return;
    }

    VFPABtnCtrl* all[7] = {
        m_btnEco, m_btnComfort, m_btnNormal, m_btnSport, m_btnRace, m_btnIndividual, m_btnOffroad
    };
    const bool avail[7] = {
        car.fpaProfiles[3], car.fpaProfiles[0], car.fpaProfiles[1],
        car.fpaProfiles[2], car.fpaProfiles[4], car.fpaProfiles[6], car.fpaProfiles[5]
    };
    VFPABtnCtrl* shown[7] = {0};
    for (int i = 0; i < 7; ++i) {
        if (all[i]) all[i]->SetVisibility(false);
    }
    if (!car.fpaProfiles[6] && m_btnHeadSetup) {
        m_btnHeadSetup->SetVisibility(false);
    }
    unsigned n = 0;
    for (unsigned i = 0; i < 7; ++i) {
        if (avail[i]) {
            if (all[i]) all[i]->SetVisibility(true);
            shown[n++] = all[i];
            // Stock 0x0029b9f4 skips Race (index 4) when Sport (index 3) is visible in region 1/2.
            if (i == 3) i = 4;
        }
    }
    SetBtnShow(n, shown);
}

// 0x0029b598 VCarFpaPage::OnCloseClicked
void VCarFpaPage::OnCloseClicked() {
    VBAPProxy::Instance()->CloseFpaPopup();
}

// 0x0029b5a8 VCarFpaPage::OnEcoClicked
void VCarFpaPage::OnEcoClicked() {
    if (!VBAPProxy::Instance()->GetCarStatus().drivingLock) {
        VBAPProxy::Instance()->OnsetBapSelectProfile(5);
        return;
    }
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->ClosePage(0x0a);
    disp->ShowCarFsgOperatePop(0x0c);
}

// 0x0029b5fc VCarFpaPage::OnComfortClicked
void VCarFpaPage::OnComfortClicked() {
    VBAPProxy::Instance()->OnsetBapSelectProfile(1);
}

// 0x0029b624 VCarFpaPage::OnNormalClicked
void VCarFpaPage::OnNormalClicked() {
    VBAPProxy::Instance()->OnsetBapSelectProfile(2);
}

// 0x0029b5e8 VCarFpaPage::OnSportClicked
void VCarFpaPage::OnSportClicked() {
    VBAPProxy::Instance()->OnsetBapSelectProfile(3);
}

// 0x0029b638 VCarFpaPage::OnRaceClicked
void VCarFpaPage::OnRaceClicked() {
    VBAPProxy::Instance()->OnsetBapSelectProfile(6);
}

// 0x0029b610 VCarFpaPage::OnOffroadClicked
void VCarFpaPage::OnOffroadClicked() {
    VBAPProxy::Instance()->OnsetBapSelectProfile(4);
}

// 0x0029b688 VCarFpaPage::OnIndividualClicked
void VCarFpaPage::OnIndividualClicked() {
    const int region = VAppConnectProxy::Instance()->GetRegionMode();
    if ((region == 1 || region == 2) && m_btnHeadSetup) {
        m_btnHeadSetup->SetVisibility(true);
    }
    VBAPProxy::Instance()->OnsetBapSelectProfile(7);
}

// 0x0029b6e0 VCarFpaPage::OnAddCloseClicked
void VCarFpaPage::OnAddCloseClicked() {}

// 0x0029b6e4 VCarFpaPage::OnAddSetupClicked
void VCarFpaPage::OnAddSetupClicked() {
    if (m_timerDisplay.isActive()) m_timerDisplay.stop();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    disp->ShowPopPage(0xa9);
    disp->ClosePage(0x0a);
}

// 0x0029b64c VCarFpaPage::OnDisplayTimeout
void VCarFpaPage::OnDisplayTimeout() {
    if (m_timerDisplay.isActive()) m_timerDisplay.stop();
    if (m_timerSelect.isActive()) m_timerSelect.stop();
    VBAPProxy::Instance()->CloseFpaPopup();
}

// 0x0029bd48 VCarFpaPage::ReceiveMsg
void VCarFpaPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 1) {
        const uint8_t sel = msg.data[0];
        if (sel == 0x49) {
            if (m_timerDisplay.isActive()) m_timerDisplay.stop();
            m_timerSelect.start(3000);
            UpdateProfile();
        } else if (sel == 0x60) {
            SetProfileLayout();
        } else if (sel == 0x0a) {
            if (VBAPProxy::Instance()->GetCarStatus().fsg[1].status != 2) {
                VDisplayProxy::Instance()->ClosePage(0x0a);
            }
        }
    } else if (msg.type == kDisplayMsgPower && msg.grp == 0x0c && msg.sub == 0x04) {
        if (VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
            VDisplayProxy::Instance()->ClosePage(0x0a);
        }
    }
}
