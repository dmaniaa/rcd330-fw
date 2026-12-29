// Stock source: display/page/popup/vconfirmcontactfailurepop.cpp
#include "display/page/popup/vconfirmcontactfailurepop.h"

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

const uint8_t kScreen = 0xa9;
const uint8_t kSlot = 0x44;
const unsigned kLineTextIds[6] = {0x910, 0x911, 0x912, 0x913, 0x914, 0x915};

} // namespace

unsigned VConContactFailurePop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x001ae2d8 VConContactFailurePop::VConContactFailurePop
VConContactFailurePop::VConContactFailurePop()
    : m_backgroundline(0), m_background(0), m_btnRetry(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401023e7, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401023e8, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401023e9, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnRetry = ControlCreator::CreateButton(this, kScreen, 0x401023ef, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnRetry) {
        if (IgdtTextItem* t = m_btnRetry->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnRetry, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnRetryClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001aeb90 VConContactFailurePop::~VConContactFailurePop
VConContactFailurePop::~VConContactFailurePop() {}

// 0x001aec14 VConContactFailurePop::Start
void VConContactFailurePop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VConContactFailurePop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x001aec64 VConContactFailurePop::OnCancelClicked
bool VConContactFailurePop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x001aec7c VConContactFailurePop::OnRetryClicked
bool VConContactFailurePop::OnRetryClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    VBTProxy::Instance()->OnBTPbDownloadAgainCmd(0);
    return true;
}

// 0x001adf78 VConContactFailurePop::InitDataToDynamicWare
void VConContactFailurePop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x13077);
    }
    if (m_btnRetry) {
        m_btnRetry->SetVisibility(true);
        m_btnRetry->SetText(0, 0x13086);
    }
    const BtState state = VBTProxy::Instance()->GetState();
    const BtDevice* hfp = state.Connected(kBtProfileHfp);
    const char* name = hfp ? hfp->name.c_str() : "";
    if (m_lines[0]) m_lines[0]->SetText(0x1309a);
    if (m_lines[1]) m_lines[1]->SetText(0x1314b);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1 || lang == 2 || lang == 3) {
        if (m_lines[2]) m_lines[2]->SetText(name, 0);
        if (m_lines[3]) m_lines[3]->SetText(0x13230);
    } else {
        if (m_lines[2]) m_lines[2]->SetText(0x13209);
        if (m_lines[3]) m_lines[3]->SetText(name, 0);
    }
    if (m_background) m_background->SetSize(800, 0x134);
    if (m_backgroundline) m_backgroundline->SetY(0xb4);
    if (m_btnRetry) m_btnRetry->SetY(0xb1);
    if (m_btnCancel) m_btnCancel->SetY(0xb1);
}
