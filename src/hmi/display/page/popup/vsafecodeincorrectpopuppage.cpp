// Stock source: display/page/popup/vsafecodeincorrectpopuppage.cpp
#include "display/page/popup/vsafecodeincorrectpopuppage.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xd9;
const unsigned kLineTextIds[6] = {0xa3b, 0xa3c, 0xa3d, 0xa3e, 0xa3f, 0xa40};

} // namespace

// 0x0037ac54 hmi_popup_safecode_incorrect_event_handler
unsigned VSafecodeIncorrectPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return VDisplayProxy::Instance()->ReleasePopupHardKey(ev->code >> 8, *VPageManager::Instance());
}

// 0x0037af8c VSafecodeIncorrectPopupPage::VSafecodeIncorrectPopupPage
VSafecodeIncorrectPopupPage::VSafecodeIncorrectPopupPage() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102575, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) {
            if (i == 0) m_lines[i]->SetText(0x167f9);
            else m_lines[i]->SetText("", 0);
        }
        AddChild(m_lines[i]);
    }
}

// 0x0037ab54 VSafecodeIncorrectPopupPage::~VSafecodeIncorrectPopupPage
VSafecodeIncorrectPopupPage::~VSafecodeIncorrectPopupPage() {}

// 0x0037af64 VSafecodeIncorrectPopupPage::Start
void VSafecodeIncorrectPopupPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// 0x0037abdc VSafecodeIncorrectPopupPage::End
void VSafecodeIncorrectPopupPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (display->GetSafeCodeRemainingAttempt() == 0) {
        display->ShowPopPage(0x70);
        display->SetSafeCodeLockingFlag(true);
    }
}

void VSafecodeIncorrectPopupPage::OnReceiveMsg(const DISPLAY_MSG&) {}

// 0x0037ac70 VSafecodeIncorrectPopupPage::InitDataToDynamicWare
void VSafecodeIncorrectPopupPage::InitDataToDynamicWare() {
    if (m_lines[0]) m_lines[0]->SetText(0x167f9);
    for (int i = 1; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
}
