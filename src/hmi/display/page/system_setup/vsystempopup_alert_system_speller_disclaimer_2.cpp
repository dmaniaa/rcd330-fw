// Stock source: display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_2.cpp
#include "display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_2.h"

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0x97;
const unsigned kLineTextIds[6] = {0x86e, 0x86f, 0x870, 0x871, 0x872, 0x873};

} // namespace

// Stock 0x001650e0 (no decompile export): hmi_popup_alert_system_speller_disclaimer_2_event_handler.
unsigned VSystemPopupAlertSystemSpellerDisclaimer2Page::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x00165800 VSystemPopupAlertSystemSpellerDisclaimer2Page::VSystemPopupAlertSystemSpellerDisclaimer2Page
VSystemPopupAlertSystemSpellerDisclaimer2Page::VSystemPopupAlertSystemSpellerDisclaimer2Page()
    : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401022a1, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x82);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
    InitDataToDynamicWare();
}

// 0x00164f88 VSystemPopupAlertSystemSpellerDisclaimer2Page::~VSystemPopupAlertSystemSpellerDisclaimer2Page
VSystemPopupAlertSystemSpellerDisclaimer2Page::~VSystemPopupAlertSystemSpellerDisclaimer2Page() {}

// 0x00164f58 VSystemPopupAlertSystemSpellerDisclaimer2Page::Start
void VSystemPopupAlertSystemSpellerDisclaimer2Page::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VSystemPopupAlertSystemSpellerDisclaimer2Page::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001650e8 VSystemPopupAlertSystemSpellerDisclaimer2Page::InitDataToDynamicWare
void VSystemPopupAlertSystemSpellerDisclaimer2Page::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x12d01);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 3) {
        if (m_lines[1]) m_lines[1]->SetText(0x12d23);
        if (m_lines[2]) m_lines[2]->SetText(0x12d40);
        if (m_lines[3]) m_lines[3]->SetText(0x12d5f);
        if (m_background) m_background->SetSize(800, 0xd2);
    } else if (lang >= 0 && lang <= 4) {
        if (m_lines[1]) m_lines[1]->SetText(0x12d23);
        if (m_background) m_background->SetSize(800, 0x82);
    }
}
