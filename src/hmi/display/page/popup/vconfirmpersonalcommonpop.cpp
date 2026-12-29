// Stock source: display/page/popup/vconfirmpersonalcommonpop.cpp
#include "display/page/popup/vconfirmpersonalcommonpop.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"

using namespace STDPlusLogicalControlLibrary;

// 0x003948ec VConfirmPersonalCommonPop::VConfirmPersonalCommonPop
VConfirmPersonalCommonPop::VConfirmPersonalCommonPop()
    : m_bg(0), m_line(0), m_btn_cancel(0), m_btn_confirm(0) {
    for (int i = 0; i < 6; ++i) m_lines[i] = 0;
    m_bg = ControlCreator::CreateCompositeBackground(this, 0xb1, 0x40102445, 0, 0, 800, 0xbc, 3);
    m_line = ControlCreator::CreateCompositeBackground(this, 0xb1, 0x40102446, 0x4e, 0x3c, 0x283, 3, 0);
    m_btn_cancel = ControlCreator::CreateButton(this, 0xb1, 0x40102447, 0x47, 0x39, 0x149, 0x45, 1);
    m_btn_confirm = ControlCreator::CreateButton(this, 0xb1, 0x4010244d, 400, 0x39, 0x149, 0x45, 1);
    if (m_btn_cancel) {
        if (!m_btn_cancel->GetTextItemCount()) m_btn_cancel->AddTextItem(new IgdtTextItem(0x953));
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnCancelClicked()));
    }
    if (m_btn_confirm) {
        if (!m_btn_confirm->GetTextItemCount()) m_btn_confirm->AddTextItem(new IgdtTextItem(0x954));
        if (IgdtTextItem* t = m_btn_confirm->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_confirm, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnConfirmClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(0x94d + static_cast<unsigned>(i));
        m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

VConfirmPersonalCommonPop::~VConfirmPersonalCommonPop() {}

void VConfirmPersonalCommonPop::Start() {
    if (m_btn_cancel) m_btn_cancel->SetText(0, 0x1e9c0u);
    if (m_btn_confirm) m_btn_confirm->SetText(0, 0x314fu);
    if (m_lines[0]) m_lines[0]->SetText(0x1e281u);
    VBasePage::Start();
}

void VConfirmPersonalCommonPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(0xa6);
}

// 0x00394f38 VConfirmPersonalCommonPop::OnConfirmClicked
void VConfirmPersonalCommonPop::OnConfirmClicked() {
    VBAPProxy* bap = VBAPProxy::Instance();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    const uint8_t action = bap->GetPersAction();
    const uint8_t target = bap->GetPersTargetUser();
    switch (action) {
    case 1:
        bap->OnSetBAPUserProfileAction(0, 1, 0);
        disp->ForceClosePage(0xa6);
        disp->ShowPopPage(0xa5);
        break;
    case 2:
        disp->ForceClosePage(0xa6);
        bap->OnSetBAPUserProfileAction(0, 4, target);
        break;
    case 3:
        disp->ForceClosePage(0xa6);
        if (bap->GetCarStatus().vehicleSpeed <= 499) {
            disp->ShowPopPage(0xb2);
        }
        bap->OnSetBAPUserProfileAction(0, 4, target);
        break;
    case 4:
        bap->OnSetBAPUserProfileAction(0, 2, 0);
        disp->ForceClosePage(0xa6);
        disp->ShowPopPage(0xa5);
        break;
    case 5:
        bap->OnSetBAPUserProfileAction(0, 3, target);
        disp->ForceClosePage(0xa6);
        disp->ShowPopPage(0xa5);
        break;
    default:
        disp->ClosePage(0xa6);
        break;
    }
}
