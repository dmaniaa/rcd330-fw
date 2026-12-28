// Stock source: display/page/car/vcar_fsg_operate.cpp
#include "display/page/car/vcar_fsg_operate.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using namespace STDPlusLogicalControlLibrary;

// 0x00282cf4 VCarFsgOperate::VCarFsgOperate
VCarFsgOperate::VCarFsgOperate()
    : m_reason(VDisplayProxy::Instance()->GetCarFsgReason()),
      m_background(0),
      m_backgroundline(0),
      m_btnOK(0) {
    m_background = ControlCreator::CreateCompositeBackground(this, 0x0c, 0x40100587, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateCompositeBackground(this, 0x0c, 0x40100588, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_btnOK = ControlCreator::CreateButton(this, 0x0c, 0x40100589, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_background) m_background->SetSize(800, 0xe4);
    if (m_backgroundline) m_backgroundline->SetRelY(100);
    if (m_btnOK) {
        m_btnOK->SetRelY(0x61);
        if (IgdtTextItem* txt = m_btnOK->GetTextItem(0)) {
            txt->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        }
        connect(m_btnOK, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(0x11d + static_cast<unsigned>(i));
        m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

void VCarFsgOperate::Start() {
    m_reason = VDisplayProxy::Instance()->GetCarFsgReason();
    InitDataToDynamicWare();
    VBasePage::Start();
}

void VCarFsgOperate::ApplyLayout(int bg_h, int line_y, int btn_y, uint32_t ok_id) {
    if (m_background) m_background->SetSize(800, bg_h);
    if (m_backgroundline) m_backgroundline->SetRelY(line_y);
    if (m_btnOK) {
        m_btnOK->SetRelY(btn_y);
        m_btnOK->SetText(0, ok_id);
    }
}

// 0x0028214c VCarFsgOperate::InitDataToDynamicWare
void VCarFsgOperate::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) m_btnOK->SetVisibility(true);
    const int lang = VDisplayProxy::Instance()->GetLanguage();

    switch (m_reason) {
    case 0:
        m_lines[0]->SetText(0x14efbu);
        if (lang == 1) {
            ApplyLayout(0xbc, 0x3c, 0x39, 0x14eecu);
        } else if (lang == 0 || lang == 2 || lang == 4) {
            m_lines[1]->SetText(0x14f80u);
            ApplyLayout(0xe4, 100, 0x61, 0x14eecu);
        } else {
            m_lines[1]->SetText(0x14f80u);
            m_lines[2]->SetText(0x14fdau);
            ApplyLayout(0x10c, 0x8c, 0x89, 0x14eecu);
        }
        break;
    case 1:
        m_lines[0]->SetText(0x15132u);
        if (lang == 1) {
            ApplyLayout(0xbc, 0x3c, 0x39, 0x15123u);
        } else if (lang == 0 || lang == 2 || lang == 4) {
            m_lines[1]->SetText(0x1516cu);
            ApplyLayout(0xe4, 100, 0x61, 0x15123u);
        } else {
            m_lines[1]->SetText(0x1516cu);
            m_lines[2]->SetText(0x151d5u);
            ApplyLayout(0x10c, 0x8c, 0x89, 0x15123u);
        }
        break;
    case 2:
        m_lines[0]->SetText(0x15004u);
        if (lang == 1) {
            ApplyLayout(0xbc, 0x3c, 0x39, 0x14ff5u);
        } else if (lang == 0 || lang == 2 || lang == 4) {
            m_lines[1]->SetText(0x150a4u);
            ApplyLayout(0xe4, 100, 0x61, 0x14ff5u);
        } else {
            m_lines[1]->SetText(0x150a4u);
            m_lines[2]->SetText(0x15100u);
            ApplyLayout(0x10c, 0x8c, 0x89, 0x14ff5u);
        }
        break;
    case 3:
        m_lines[0]->SetText(0x14d23u);
        if (lang == 1) {
            ApplyLayout(0xbc, 0x3c, 0x39, 0x14d14u);
        } else if (lang == 0 || lang == 2) {
            m_lines[1]->SetText(0x14db4u);
            ApplyLayout(0xe4, 100, 0x61, 0x14d14u);
        } else {
            m_lines[1]->SetText(0x14db4u);
            m_lines[2]->SetText(0x14e1bu);
            ApplyLayout(0x10c, 0x8c, 0x89, 0x14d14u);
        }
        break;
    case 4:
        m_lines[0]->SetText(0x15201u);
        if (lang == 0 || lang == 1) {
            ApplyLayout(0xbc, 0x3c, 0x39, 0x151f2u);
        } else {
            m_lines[1]->SetText(0x1528bu);
            ApplyLayout(0xe4, 100, 0x61, 0x151f2u);
        }
        break;
    case 5:
        m_lines[0]->SetText(0x14e4fu);
        if (lang == 0 || lang == 1) {
            ApplyLayout(0xbc, 0x3c, 0x39, 0x14e40u);
        } else {
            m_lines[1]->SetText(0x14ecdu);
            ApplyLayout(0xe4, 100, 0x61, 0x14e40u);
        }
        break;
    default:
        m_lines[0]->SetText(0x152a5u);
        if (lang == 0 || lang == 1) {
            ApplyLayout(0xbc, 0x3c, 0x39, 0x15296u);
        } else {
            m_lines[1]->SetText(0x152b9u);
            ApplyLayout(0xe4, 100, 0x61, 0x15296u);
        }
        break;
    }
}

void VCarFsgOperate::OnBtnOKClicked() {
    VDisplayProxy* disp = VDisplayProxy::Instance();
    for (uint8_t slot = 3; slot <= 9; ++slot) {
        if (disp->GetPopPageState(slot) == VDisplayProxy::kPopShown) {
            disp->ForceClosePage(slot);
        }
    }
    disp->RemovePage(0x0c);
}
