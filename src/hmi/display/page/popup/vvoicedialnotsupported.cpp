// Stock source: display/page/popup/vvoicedialnotsupported.cpp
#include "display/page/popup/vvoicedialnotsupported.h"

#include <QtCore/QTimer>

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

const uint8_t kScreen = 0xc7;
const uint8_t kSlot = 0x8a;
const unsigned kLineTextIds[6] = {0x9e1, 0x9e2, 0x9e3, 0x9e4, 0x9e5, 0x9e6};

} // namespace

// 0x0023a168 hmi_eventhandler_popup_voice_dial_not_supported
unsigned vvoicedialnotsupported::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0023a54c vvoicedialnotsupported::vvoicedialnotsupported
vvoicedialnotsupported::vvoicedialnotsupported() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102524, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x5a);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
    QTimer::singleShot(2000, this, SLOT(OnHidepage()));
}

// 0x0023aafc vvoicedialnotsupported::~vvoicedialnotsupported
vvoicedialnotsupported::~vvoicedialnotsupported() {}

// 0x0023ab80 vvoicedialnotsupported::Start
void vvoicedialnotsupported::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void vvoicedialnotsupported::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x0023abd0 vvoicedialnotsupported::OnHidepage
void vvoicedialnotsupported::OnHidepage() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
}

// 0x0023abec vvoicedialnotsupported::TouchScreenEvent
void vvoicedialnotsupported::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    (void)x;
    (void)y;
    if (raw_type == 5 && IsActive()) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x0023a1e4 vvoicedialnotsupported::InitDataToDynamicWare
void vvoicedialnotsupported::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x14953);
}
