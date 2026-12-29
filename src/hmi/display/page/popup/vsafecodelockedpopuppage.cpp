// Stock source: display/page/popup/vsafecodelockedpopuppage.cpp
#include "display/page/popup/vsafecodelockedpopuppage.h"

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xda;
const unsigned kLineTextIds[6] = {0xa41, 0xa42, 0xa43, 0xa44, 0xa45, 0xa46};

} // namespace

// 0x0037b544 hmi_popup_safecode_locked_event_handler
unsigned VSafecodeLockedPopupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return VDisplayProxy::Instance()->ReleasePopupHardKey(ev->code >> 8, *VPageManager::Instance());
}

// 0x0037b8a8 VSafecodeLockedPopupPage::VSafecodeLockedPopupPage
VSafecodeLockedPopupPage::VSafecodeLockedPopupPage()
    : m_background(0),
      m_lock_minute(VDisplayProxy::Instance()->GetSafeCodeLockMinute()) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102577, 0, -3, 800, 0x82, 3);
    if (m_background) m_background->SetSize(800, 0x82);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) {
            if (i == 0) m_lines[i]->SetText(0x186ea);
            else if (i == 1) m_lines[i]->SetTextArg(0x18785, QString::number(m_lock_minute));
            else m_lines[i]->SetText("", 0);
        }
        AddChild(m_lines[i]);
    }
}

// 0x0037be94 VSafecodeLockedPopupPage::~VSafecodeLockedPopupPage
VSafecodeLockedPopupPage::~VSafecodeLockedPopupPage() {}

// 0x0037bf18 VSafecodeLockedPopupPage::Start
void VSafecodeLockedPopupPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

// Stock 0x0037bf40 (no decompile export): VSafecodeLockedPopupPage::End
void VSafecodeLockedPopupPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// Stock 0x0037bf58 (no decompile export): VSafecodeLockedPopupPage::ReceiveMsg
void VSafecodeLockedPopupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgDisplay && msg.grp == 3) {
        m_lock_minute = VDisplayProxy::Instance()->GetSafeCodeLockMinute();
        InitDataToDynamicWare();
    }
}

// 0x0037b560 VSafecodeLockedPopupPage::InitDataToDynamicWare
void VSafecodeLockedPopupPage::InitDataToDynamicWare() {
    if (m_lines[0]) m_lines[0]->SetText(0x186ea);
    if (m_lines[1]) m_lines[1]->SetTextArg(0x18785, QString::number(m_lock_minute));
    for (int i = 2; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
}
