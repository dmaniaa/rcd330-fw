// Stock source: display/page/popup/vsafecodeunlockassemblylinepopuppage.cpp
#include "display/page/popup/vsafecodeunlockassemblylinepopuppage.h"

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xdb;
const unsigned kLineTextIds[6] = {0xa47, 0xa48, 0xa49, 0xa4a, 0xa4b, 0xa4c};

} // namespace

// 0x0037c0e0 hmi_popup_safecode_unlock_assembly_line_event_handler
unsigned VSafecodeUnlockAssemblyLinePopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return VDisplayProxy::Instance()->ReleasePopupHardKey(ev->code >> 8, *VPageManager::Instance());
}

// 0x0037c46c VSafecodeUnlockAssemblyLinePopupPage::VSafecodeUnlockAssemblyLinePopupPage
VSafecodeUnlockAssemblyLinePopupPage::VSafecodeUnlockAssemblyLinePopupPage()
    : m_background(0),
      m_unlock_count(VDisplayProxy::Instance()->GetSafeCodeAssemblyUnlockCount()) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102579, 0, -3, 800, 0x82, 3);
    if (m_background) m_background->SetSize(800, 0x82);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) {
            if (i == 0) m_lines[i]->SetText(0x187fd);
            else if (i == 1) m_lines[i]->SetTextArg(0x18811, QString::number(m_unlock_count));
            else m_lines[i]->SetText("", 0);
        }
        AddChild(m_lines[i]);
    }
}

// 0x0037bfe4 VSafecodeUnlockAssemblyLinePopupPage::~VSafecodeUnlockAssemblyLinePopupPage
VSafecodeUnlockAssemblyLinePopupPage::~VSafecodeUnlockAssemblyLinePopupPage() {}

// 0x0037c444 VSafecodeUnlockAssemblyLinePopupPage::Start
void VSafecodeUnlockAssemblyLinePopupPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x0037c06c VSafecodeUnlockAssemblyLinePopupPage::End
void VSafecodeUnlockAssemblyLinePopupPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
    if (VPowerProxy::Instance()->GetPowerState() == 6) {
        VPowerProxy::Instance()->RequestShutdownRadio();
        return;
    }
    VDisplayProxy::Instance()->LockSafeCode();
}

void VSafecodeUnlockAssemblyLinePopupPage::OnReceiveMsg(const DISPLAY_MSG&) {}

// 0x0037c0fc VSafecodeUnlockAssemblyLinePopupPage::InitDataToDynamicWare
void VSafecodeUnlockAssemblyLinePopupPage::InitDataToDynamicWare() {
    if (m_lines[0]) m_lines[0]->SetText(0x187fd);
    if (m_lines[1]) m_lines[1]->SetTextArg(0x18811, QString::number(m_unlock_count));
    for (int i = 2; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
}
