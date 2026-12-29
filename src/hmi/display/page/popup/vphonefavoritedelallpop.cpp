// Stock source: display/page/popup/vphonefavoritedelallpop.cpp
#include "display/page/popup/vphonefavoritedelallpop.h"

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

const uint8_t kScreen = 0xb8;
const uint8_t kSlot = 0x2c;
const unsigned kLineTextIds[6] = {0x982, 0x983, 0x984, 0x985, 0x986, 0x987};

} // namespace

// 0x00186b5c scr_popup_confirm_phone_favorite_del_all_event_handler
unsigned VPhoneFavoriteDelAllPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x00187540 VPhoneFavoriteDelAllPop::VPhoneFavoriteDelAllPop
VPhoneFavoriteDelAllPop::VPhoneFavoriteDelAllPop()
    : m_backgroundline(0), m_background(0), m_btnDelete(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401024b5, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401024b6, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401024b7, 0x47, 0x39, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnDelete = ControlCreator::CreateButton(this, kScreen, 0x401024bd, 400, 0x39, 0x149, 0x45, 1);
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

// 0x00187df0 VPhoneFavoriteDelAllPop::~VPhoneFavoriteDelAllPop
VPhoneFavoriteDelAllPop::~VPhoneFavoriteDelAllPop() {}

// 0x00187e74 VPhoneFavoriteDelAllPop::Start
void VPhoneFavoriteDelAllPop::Start() {
    InitDataToDynamicWare();
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VPhoneFavoriteDelAllPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00187ec4 VPhoneFavoriteDelAllPop::OnCancelClicked
bool VPhoneFavoriteDelAllPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00187edc VPhoneFavoriteDelAllPop::OnDeleteClicked
bool VPhoneFavoriteDelAllPop::OnDeleteClicked() {
    VBTProxy::Instance()->OnBTDelAllFavoritesCmd();
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00186c10 VPhoneFavoriteDelAllPop::InitDataToDynamicWare
void VPhoneFavoriteDelAllPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x146b8);
    }
    if (m_btnDelete) {
        m_btnDelete->SetVisibility(true);
        m_btnDelete->SetText(0, 0x146c7);
    }
    if (m_lines[0]) m_lines[0]->SetText(0x146db);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0) {
        if (m_lines[1]) m_lines[1]->SetText(0x1477e);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnDelete) m_btnDelete->SetY(0x61);
        if (m_btnCancel) m_btnCancel->SetY(0x61);
    } else if (lang >= 1 && lang <= 4) {
        if (m_background) m_background->SetSize(800, 0xbc);
        if (m_backgroundline) m_backgroundline->SetY(0x3c);
        if (m_btnDelete) m_btnDelete->SetY(0x39);
        if (m_btnCancel) m_btnCancel->SetY(0x39);
    }
}
