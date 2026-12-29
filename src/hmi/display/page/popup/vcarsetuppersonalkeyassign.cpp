// Stock source: display/page/popup/vcarsetuppersonalkeyassign.cpp
#include "display/page/popup/vcarsetuppersonalkeyassign.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"

using namespace STDPlusLogicalControlLibrary;

// 0x003a7fd0 VConfirmPersonalAssignKeyPop::VConfirmPersonalAssignKeyPop
VConfirmPersonalAssignKeyPop::VConfirmPersonalAssignKeyPop()
    : m_bg(0), m_line(0), m_btn_cancel(0), m_btn_confirm(0) {
    for (int i = 0; i < 4; ++i) m_lines[i] = 0;
    m_bg = ControlCreator::CreateCompositeBackground(this, 0xb2, 0x40102453, 0, 0, 800, 0xe4, 3);
    m_line = ControlCreator::CreateCompositeBackground(this, 0xb2, 0x40102454, 0x4e, 0x3c, 0x283, 3, 0);
    m_btn_cancel = ControlCreator::CreateButton(this, 0xb2, 0x40102456, 0x47, 0x39, 0x149, 0x45, 1);
    m_btn_confirm = ControlCreator::CreateButton(this, 0xb2, 0x4010245c, 400, 0x39, 0x149, 0x45, 1);
    if (m_btn_cancel) {
        if (!m_btn_cancel->GetTextItemCount()) m_btn_cancel->AddTextItem(new IgdtTextItem(0x95b));
        if (IgdtTextItem* t = m_btn_cancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnCancelClicked()));
    }
    if (m_btn_confirm) {
        if (!m_btn_confirm->GetTextItemCount()) m_btn_confirm->AddTextItem(new IgdtTextItem(0x95c));
        if (IgdtTextItem* t = m_btn_confirm->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_confirm, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnConfirmClicked()));
    }
    for (int i = 0; i < 4; ++i) {
        m_lines[i] = new IgdtTextItem(0x955 + static_cast<unsigned>(i));
        m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

VConfirmPersonalAssignKeyPop::~VConfirmPersonalAssignKeyPop() {}

void VConfirmPersonalAssignKeyPop::Start() {
    if (m_btn_cancel) m_btn_cancel->SetText(0, 0x1e9c0u);
    if (m_btn_confirm) m_btn_confirm->SetText(0, 0x314fu);
    if (m_lines[0]) m_lines[0]->SetText(0x1e0fau);
    VBasePage::Start();
}

void VConfirmPersonalAssignKeyPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(0xad);
}

// 0x003a8648 VConfirmPersonalAssignKeyPop::OnConfirmClicked
void VConfirmPersonalAssignKeyPop::OnConfirmClicked() {
    VBAPProxy* bap = VBAPProxy::Instance();
    VDisplayProxy* disp = VDisplayProxy::Instance();
    const CarStatus car = bap->GetCarStatus();
    if (!car.persKeyAssign) {
        bap->SetPersAction(car.persStatus == 0 ? 7 : 6);
        disp->ShowPopPage(0xae);
    }
    disp->ForceClosePage(0xad);
    bap->OnSetBAPUserProfileAction(0, 5, car.persActiveUser);
}
