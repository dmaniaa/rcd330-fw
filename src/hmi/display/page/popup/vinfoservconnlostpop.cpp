// Stock source: display/page/popup/vinfoservconnlostpop.cpp
#include "display/page/popup/vinfoservconnlostpop.h"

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

const uint8_t kScreen = 0xc3;
const uint8_t kSlot = 0x52;
const unsigned kLineTextIds[6] = {0x9c7, 0x9c8, 0x9c9, 0x9ca, 0x9cb, 0x9cc};

} // namespace

// 0x001aabf0 scr_popup_info_bt_serv_conn_lost_event_handler
unsigned VInfoServConnLostPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001aaed8 VInfoServConnLostPop::VInfoServConnLostPop
VInfoServConnLostPop::VInfoServConnLostPop() : m_background(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x40102511, 0, -3, 800, 0x5a, 3);
    if (m_background) m_background->SetSize(800, 0x82);
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

VInfoServConnLostPop::~VInfoServConnLostPop() {}

// 0x001aaeb0 VInfoServConnLostPop::Start
void VInfoServConnLostPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VInfoServConnLostPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001aab84 VInfoServConnLostPop::TouchScreenEvent
void VInfoServConnLostPop::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    (void)x;
    (void)y;
    if (raw_type == 5 && IsActive()) {
        VDisplayProxy::Instance()->ForceClosePage(kSlot);
    }
}

// 0x001aaca4 VInfoServConnLostPop::InitDataToDynamicWare
void VInfoServConnLostPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_lines[1]) m_lines[1]->SetText(0x14cd3);
    uint32_t res = 1;
    uint16_t prof = 0;
    QString name;
    VBTProxy::Instance()->GetDisConnDev(&res, &prof, &name);
    const uint8_t svc = VBTProxy::Instance()->GetDisconnLostService();
    if (res == 0) {
        if (svc == 0) {
            const QByteArray utf8 = name.toUtf8();
            if (m_lines[0]) m_lines[0]->SetText(utf8.constData(), 0);
        } else if (svc == 2) {
            if (m_lines[0]) m_lines[0]->SetText(0xeac5);
        } else if (svc == 8) {
            if (m_lines[0]) m_lines[0]->SetText(0xeb39);
        }
    }
}
