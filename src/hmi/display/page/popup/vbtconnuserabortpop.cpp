// Stock source: display/page/popup/vbtconnuserabortpop.cpp
#include "display/page/popup/vbtconnuserabortpop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x9a;
const uint8_t kSlot = 0x3b;
const unsigned kLineTextIds[6] = {0x881, 0x882, 0x883, 0x884, 0x885, 0x886};

} // namespace

unsigned VBTConnUserAbortPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00194a7c VBTConnUserAbortPop::VBTConnUserAbortPop
VBTConnUserAbortPop::VBTConnUserAbortPop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401022ab, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401022ac, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x401022ad, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btnOK) {
        if (IgdtTextItem* t = m_btnOK->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnOK, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00194f00 VBTConnUserAbortPop::~VBTConnUserAbortPop
VBTConnUserAbortPop::~VBTConnUserAbortPop() {}

// 0x00194f84 VBTConnUserAbortPop::Start
void VBTConnUserAbortPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VBTConnUserAbortPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00194fd4 VBTConnUserAbortPop::OnOKClicked
bool VBTConnUserAbortPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00193e98 VBTConnUserAbortPop::InitDataToDynamicWare
void VBTConnUserAbortPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x1189b);
    }
    uint16_t profile = 0;
    QString qname;
    VBTProxy::Instance()->GetAbortConnDev(&profile, &qname);
    const QByteArray name = qname.toUtf8();
    if (m_lines[2]) m_lines[2]->SetText(name.constData(), 0);
    uint32_t prof_str = 0;
    const uint16_t masked = profile & 0x0a;
    if (masked == 10) prof_str = 0xe987;
    else if (masked == 2) prof_str = 0xeac5;
    else if (masked == 8) prof_str = 0xeb39;
    if (prof_str != 0) {
        if (m_lines[0]) m_lines[0]->SetText(prof_str);
        if (m_lines[1]) m_lines[1]->SetText(0x11a06);
        if (m_lines[3]) m_lines[3]->SetText(0x11a34);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnOK) m_btnOK->SetY(0xb1);
    }
}
