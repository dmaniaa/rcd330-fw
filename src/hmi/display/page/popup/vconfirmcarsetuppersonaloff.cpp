// Stock source: display/page/popup/vconfirmcarsetuppersonaloff.cpp
#include "display/page/popup/vconfirmcarsetuppersonaloff.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"

using namespace STDPlusLogicalControlLibrary;

// 0x003a89ac VConfirmCarSetupPersonalOff::VConfirmCarSetupPersonalOff
VConfirmCarSetupPersonalOff::VConfirmCarSetupPersonalOff()
    : m_bg(0), m_line(0), m_btn_cancel(0), m_btn_confirm(0) {
    m_bg = ControlCreator::CreateCompositeBackground(this, 0xb3, 0x40102462, 0, 0, 800, 0xbc, 3);
    m_line = ControlCreator::CreateCompositeBackground(this, 0xb3, 0x40102463, 0x4e, 0x3c, 0x283, 3, 0);
    m_btn_cancel = ControlCreator::CreateButton(this, 0xb3, 0x40102465, 0x47, 0x39, 0x149, 0x45, 1);
    m_btn_confirm = ControlCreator::CreateButton(this, 0xb3, 0x4010246b, 400, 0x39, 0x149, 0x45, 1);
    if (m_btn_cancel) {
        if (!m_btn_cancel->GetTextItemCount()) m_btn_cancel->AddTextItem(new IgdtTextItem(0x963));
        m_btn_cancel->SetText(0, 0x1e9c0u);
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnCancelClicked()));
    }
    if (m_btn_confirm) {
        if (!m_btn_confirm->GetTextItemCount()) m_btn_confirm->AddTextItem(new IgdtTextItem(0x964));
        m_btn_confirm->SetText(0, 0x314fu);
        if (IgdtTextItem* t = m_btn_confirm->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_confirm, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnConfirmClicked()));
    }
}

VConfirmCarSetupPersonalOff::~VConfirmCarSetupPersonalOff() {}

void VConfirmCarSetupPersonalOff::Start() {
    VBasePage::Start();
}

void VConfirmCarSetupPersonalOff::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(0xaf);
}

void VConfirmCarSetupPersonalOff::OnConfirmClicked() {
    VBAPProxy* bap = VBAPProxy::Instance();
    const uint8_t key_assign = bap->GetCarStatus().persKeyAssign;
    VDisplayProxy::Instance()->ClosePage(0xaf);
    bap->OnSetBAPPersonalStatus(0, key_assign);
}
