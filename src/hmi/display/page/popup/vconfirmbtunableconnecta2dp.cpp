// Stock source: display/page/popup/vconfirmbtunableconnecta2dp.cpp
#include "display/page/popup/vconfirmbtunableconnecta2dp.h"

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

const uint8_t kScreen = 0xb0;
const uint8_t kSlot = 0x8e;
const unsigned kLineTextIds[6] = {0x946, 0x947, 0x948, 0x949, 0x94a, 0x94b};

} // namespace

// 0x002bdc18 VConfirmBTUnableConnectA2dp::IgdtKeyHandler
unsigned VConfirmBTUnableConnectA2dp::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysApp, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x002be018 VConfirmBTUnableConnectA2dp::VConfirmBTUnableConnectA2dp
VConfirmBTUnableConnectA2dp::VConfirmBTUnableConnectA2dp() : m_backgroundline(0), m_background(0), m_btn_ok(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010243d, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010243e, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btn_ok = ControlCreator::CreateButton(this, kScreen, 0x4010243f, 0x47, 0x39, 0x292, 0x45, 1);
    if (m_btn_ok) {
        if (IgdtTextItem* t = m_btn_ok->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_ok, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnOKClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x002be790 VConfirmBTUnableConnectA2dp::~VConfirmBTUnableConnectA2dp
VConfirmBTUnableConnectA2dp::~VConfirmBTUnableConnectA2dp() {}

// 0x002be814 VConfirmBTUnableConnectA2dp::Start
void VConfirmBTUnableConnectA2dp::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

// Stock 0x002be83c (VConfirmBTUnableConnectA2dp::Stop; no decompile export)
void VConfirmBTUnableConnectA2dp::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

void VConfirmBTUnableConnectA2dp::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x002be864 VConfirmBTUnableConnectA2dp::OnOKClicked
bool VConfirmBTUnableConnectA2dp::OnOKClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x002bdc98 VConfirmBTUnableConnectA2dp::InitDataToDynamicWare
void VConfirmBTUnableConnectA2dp::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btn_ok) {
        m_btn_ok->SetVisibility(true);
        m_btn_ok->SetText(0, 0x143dd);
    }
    if (m_lines[0]) m_lines[0]->SetText(VBTProxy::Instance()->GetA2dpUnableConnectedDeviceName(), 0);
    if (m_lines[1]) m_lines[1]->SetText(0x143ec);
    if (m_lines[2]) m_lines[2]->SetText(0x1447b);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 1) {
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btn_ok) m_btn_ok->SetY(0x89);
    } else {
        if (m_lines[3]) m_lines[3]->SetText(0x14536);
        if (m_background) m_background->SetSize(800, 0x134);
        if (m_backgroundline) m_backgroundline->SetY(0xb4);
        if (m_btn_ok) m_btn_ok->SetY(0xb1);
    }
}
