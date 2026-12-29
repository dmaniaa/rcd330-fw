// Stock source: display/page/popup/valertprofiledisconnpo.cpp
#include "display/page/popup/valertprofiledisconnpop.h"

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

const uint8_t kScreen = 0x8c;
const uint8_t kSlot = 0x40;
const unsigned kLineTextIds[6] = {0x819, 0x81a, 0x81b, 0x81c, 0x81d, 0x81e};

} // namespace

unsigned VAlertProfileDisconnPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001a7aac VAlertProfileDisconnPop::VAlertProfileDisconnPop
VAlertProfileDisconnPop::VAlertProfileDisconnPop()
    : m_backgroundline(0), m_background(0), m_btnOK(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102233, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x40102234, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnOK = ControlCreator::CreateButton(this, kScreen, 0x40102235, 0x47, 0x39, 0x292, 0x45, 1);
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

// 0x001a8248 VAlertProfileDisconnPop::~VAlertProfileDisconnPop
VAlertProfileDisconnPop::~VAlertProfileDisconnPop() {}

// 0x001a82cc VAlertProfileDisconnPop::Start
void VAlertProfileDisconnPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VAlertProfileDisconnPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001a831c VAlertProfileDisconnPop::OnOKClicked
bool VAlertProfileDisconnPop::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x001a7548 VAlertProfileDisconnPop::InitDataToDynamicWare
void VAlertProfileDisconnPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnOK) {
        m_btnOK->SetVisibility(true);
        m_btnOK->SetText(0, 0x11e90);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x11e9f);
    if (m_lines[1]) m_lines[1]->SetText(0x11eb4);
    if (m_lines[2]) m_lines[2]->SetText(0x11f32);
    if (m_lines[3]) m_lines[3]->SetText(0x11f66);

    uint32_t res = 0;
    uint16_t profile = 0;
    QString qname;
    VBTProxy::Instance()->GetDisConnDev(&res, &profile, &qname);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    const uint16_t masked = profile & 0x0a;
    if (res != 0) {
        IgdtTextItem* prof_slot = (lang == 2) ? m_lines[2] : (lang == 3 ? m_lines[1] : m_lines[0]);
        if (masked == 2 && prof_slot) prof_slot->SetText(0xeac5);
        else if (masked == 8 && prof_slot) prof_slot->SetText(0xeb39);
    }
    const QByteArray name = qname.toUtf8();
    if (lang == 0) {
        if (m_lines[1]) m_lines[1]->SetText(0x11eb4);
        if (m_lines[2]) m_lines[2]->SetText(name.constData(), 0);
        if (m_lines[3]) m_lines[3]->SetText("", 0);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnOK) m_btnOK->SetY(0x89);
    } else if (lang == 1) {
        if (m_lines[1]) m_lines[1]->SetText(0x11eb4);
        if (m_lines[2]) m_lines[2]->SetText(name.constData(), 0);
        if (m_lines[3]) m_lines[3]->SetText(0x11f66);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnOK) m_btnOK->SetY(0xb1);
    } else if (lang == 2 || lang == 3) {
        if (m_lines[0]) m_lines[0]->SetText(0x11e9f);
        if (lang == 2 && m_lines[1]) m_lines[1]->SetText(0x11eb4);
        if (lang == 3 && m_lines[2]) m_lines[2]->SetText(0x11f32);
        if (m_lines[3]) m_lines[3]->SetText(0x11f66);
        if (m_lines[4]) m_lines[4]->SetText(name.constData(), 0);
        if (m_background) m_background->SetSize(800, 0x15c);
        if (m_backgroundline) m_backgroundline->SetY(0xdc);
        if (m_btnOK) m_btnOK->SetY(0xd9);
    } else if (lang == 4) {
        if (m_lines[1]) m_lines[1]->SetText(0x11eb4);
        if (m_lines[2]) m_lines[2]->SetText(0x11f32);
        if (m_lines[3]) m_lines[3]->SetText(name.constData(), 0);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btnOK) m_btnOK->SetY(0xb1);
    }
}
