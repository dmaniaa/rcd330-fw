// Stock source: display/page/car/vcar_individual_profile_setup.cpp
#include "display/page/car/vcar_individual_profile_setup.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/car/vcar_mfa.h"
#include "display/page/car/vcarsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
const uint8_t kScrCarIndividual = 0x0d;
} // namespace

// 0x003624f4 VCarIndividualProfileSetupPage::VCarIndividualProfileSetupPage
VCarIndividualProfileSetupPage::VCarIndividualProfileSetupPage()
    : m_list(0), m_scrollbar(0), m_btn_cancel(0), m_btn_restore(0) {
    ControlCreator::CreateCompositeBackground(this, kScrCarIndividual, 0x4010070c, 0x1e, 0x3f, 0x2e4, 0x1a1, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarIndividual, 0x4010058f, -40, 0, 0x371, 0x224, 3);
    IgdtButton* btn_back = ControlCreator::CreateButton(this, kScrCarIndividual, 0x4010070e, 0x2b2, 1, 0x3d, 0x3d, 1);
    if (btn_back) connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    ControlCreator::CreateCompositeBackground(this, kScrCarIndividual, 0x40100714, 0x1e, 0x3d, 0x2e4, 0x0c, 1);
    hmi_wrapper_igdt_set_text_id(0x19a, 0x3cc2u);

    m_scrollbar = CreateCarMfaScrollbar();
    if (m_scrollbar) AddChild(m_scrollbar);

    ControlCreator::CreateCompositeBackground(this, kScrCarIndividual, 0x40100578, 0, 0, 800, 0x1e0, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarIndividual, 0x40100753, 0, 0, 800, 0xbc, 3);
    ControlCreator::CreateCompositeBackground(this, kScrCarIndividual, 0x40100754, 0x4e, 0x8c, 0x283, 3, 0);
    m_btn_cancel = ControlCreator::CreateButton(this, kScrCarIndividual, 0x40100755, 0x47, 0x89, 0x149, 0x45, 1);
    m_btn_restore = ControlCreator::CreateButton(this, kScrCarIndividual, 0x4010075b, 400, 0x89, 0x149, 0x45, 1);
    if (m_btn_cancel) {
        if (!m_btn_cancel->GetTextItemCount()) m_btn_cancel->AddTextItem(new IgdtTextItem(0x1ab));
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnCancelClicked()));
    }
    if (m_btn_restore) {
        if (!m_btn_restore->GetTextItemCount()) m_btn_restore->AddTextItem(new IgdtTextItem(0x1ac));
        connect(m_btn_restore, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRestoreClicked()));
    }
    hmi_wrapper_igdt_set_branch(0x100026f, 0);
}

VCarIndividualProfileSetupPage::~VCarIndividualProfileSetupPage() {}

// 0x00361754 VCarIndividualProfileSetupPage::Start
void VCarIndividualProfileSetupPage::Start() {
    VBasePage::Start();
    VCarSetupData::Instance()->SetCursorShowFlag(true);
    VBAPProxy::Instance()->OnSetBAPReadFPALength();
    hmi_wrapper_igdt_set_branch(0x100026f, 0);
    UpdateListView();
}

void VCarIndividualProfileSetupPage::Resume() {
    VBasePage::Resume();
    UpdateListView();
}

// 0x00360e50 VCarIndividualProfileSetupPage::UpdateListView
void VCarIndividualProfileSetupPage::UpdateListView() {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fpaLength > 0 && car.fpaCount == 0) {
        VBAPProxy::Instance()->OnSetBAPReadFPAConfig(0, car.fpaLength);
    }
}

void VCarIndividualProfileSetupPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrCarIndividual);
}

void VCarIndividualProfileSetupPage::OnCancelClicked() {
    hmi_wrapper_igdt_set_branch(0x100026f, 0);
}

void VCarIndividualProfileSetupPage::OnRestoreClicked() {
    VBAPProxy::Instance()->OnSetBAPResetIndividualProfile();
    hmi_wrapper_igdt_set_branch(0x100026f, 0);
}

void VCarIndividualProfileSetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgPower && VPowerProxy::Instance()->GetIgnitionStatus() == 0) {
        VDisplayProxy::Instance()->RemovePage(kScrCarIndividual);
        return;
    }
    if (msg.type == kDisplayMsgBap && msg.grp == 0x70 && msg.sub == 1 && msg.len >= 2 &&
        msg.data[0] == 0x7a) {
        UpdateListView();
    }
    VBasePage::OnReceiveMsg(msg);
}
