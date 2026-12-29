// Stock source: display/page/popup/vbtbondingsuccesspop.cpp
#include "display/page/popup/vbtbondingsuccesspop.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x79;
const uint8_t kSlot = 0x4f;
const unsigned kLineTextIds[6] = {0x79f, 0x7a0, 0x7a1, 0x7a2, 0x7a3, 0x7a4};

} // namespace

unsigned VBTBondingSuccessPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00129a30 VBTBondingSuccessPop::VBTBondingSuccessPop
VBTBondingSuccessPop::VBTBondingSuccessPop() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401021b4, 0, 0, 800, 0x82, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001296c8 VBTBondingSuccessPop::~VBTBondingSuccessPop
VBTBondingSuccessPop::~VBTBondingSuccessPop() {}

// 0x00129a08 VBTBondingSuccessPop::Start
void VBTBondingSuccessPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VBTBondingSuccessPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001297d4 VBTBondingSuccessPop::InitDataToDynamicWare
void VBTBondingSuccessPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    const QByteArray name = VBTProxy::Instance()->GetRemoteDeviceName().toUtf8();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1) {
        if (m_lines[0]) m_lines[0]->SetText(0x14b2d);
        if (m_background) m_background->SetSize(800, 0x5a);
    } else {
        if (m_lines[0]) m_lines[0]->SetText(0x14b2d);
        if (m_lines[1]) m_lines[1]->SetText(name.constData(), 0);
        if (m_background) m_background->SetSize(800, 0x82);
    }
}
