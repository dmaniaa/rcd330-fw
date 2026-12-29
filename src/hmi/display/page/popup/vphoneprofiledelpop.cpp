// Stock source: display/page/popup/vphoneprofiledelpop.cpp
#include "display/page/popup/vphoneprofiledelpop.h"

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
#include "display/page/phone_setup/vprofiledeletepage.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xba;
const uint8_t kSlot = 0x2d;
const unsigned kLineTextIds[6] = {0x98f, 0x990, 0x991, 0x992, 0x993, 0x994};

} // namespace

// 0x00181c1c scr_popup_confirm_phone_profile_del_event_handler
unsigned VPhoneProfileDelPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00182ee8 VPhoneProfileDelPop::VPhoneProfileDelPop
VPhoneProfileDelPop::VPhoneProfileDelPop()
    : m_profile_index(-1), m_backgroundline(0), m_background(0), m_btnDelete(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401024d4, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401024d5, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401024d6, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnDelete = ControlCreator::CreateButton(this, kScreen, 0x401024dc, 400, 0x39, 0x149, 0x45, 1);
    if (m_btnDelete) {
        if (IgdtTextItem* t = m_btnDelete->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnDelete, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnDeleteClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x001837a0 VPhoneProfileDelPop::~VPhoneProfileDelPop
VPhoneProfileDelPop::~VPhoneProfileDelPop() {}

// 0x00183824 VPhoneProfileDelPop::Start
void VPhoneProfileDelPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VPhoneProfileDelPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00183874 VPhoneProfileDelPop::OnCancelClicked
bool VPhoneProfileDelPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0018388c VPhoneProfileDelPop::OnDeleteClicked
bool VPhoneProfileDelPop::OnDeleteClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    const BtState state = VBTProxy::Instance()->GetState();
    if (m_profile_index >= 0 && static_cast<size_t>(m_profile_index) < state.other_profiles.size()) {
        VBTProxy::Instance()->OnBTDelOneProfileCmd(state.other_profiles[static_cast<size_t>(m_profile_index)].id);
    }
    return true;
}

// 0x00181cd0 VPhoneProfileDelPop::InitDataToDynamicWare
void VPhoneProfileDelPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x1479b);
    }
    if (m_btnDelete) {
        m_btnDelete->SetVisibility(true);
        m_btnDelete->SetText(0, 0x147aa);
    }
    if (VProfileDelPage* page = dynamic_cast<VProfileDelPage*>(VPageManager::Instance()->FindPage(0x68))) {
        m_profile_index = page->GetDeleteProfileIndex();
    }
    const BtState state = VBTProxy::Instance()->GetState();
    std::string prof_name;
    if (m_profile_index >= 0 && static_cast<size_t>(m_profile_index) < state.other_profiles.size()) {
        prof_name = state.other_profiles[static_cast<size_t>(m_profile_index)].name;
    }
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 1) {
        if (m_lines[0]) m_lines[0]->SetText(prof_name.c_str(), 0);
        if (m_lines[1]) m_lines[1]->SetText(0x147ce);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnDelete) m_btnDelete->SetY(0x61);
        if (m_btnCancel) m_btnCancel->SetY(0x61);
    } else if (lang == 2) {
        if (m_lines[0]) m_lines[0]->SetText(0x147be);
        if (m_lines[1]) m_lines[1]->SetText(0x147ce);
        if (m_lines[2]) m_lines[2]->SetText(prof_name.c_str(), 0);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnDelete) m_btnDelete->SetY(0x89);
        if (m_btnCancel) m_btnCancel->SetY(0x89);
    } else if (lang == 3 || lang == 4) {
        if (m_lines[0]) m_lines[0]->SetText(prof_name.c_str(), 0);
        if (m_lines[1]) m_lines[1]->SetText(0x147ce);
        if (m_lines[2]) m_lines[2]->SetText(0x1483f);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnDelete) m_btnDelete->SetY(0x89);
        if (m_btnCancel) m_btnCancel->SetY(0x89);
    }
}
