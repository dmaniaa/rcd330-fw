// Stock source: display/page/popup/vphonefavoritedelpop.cpp
#include "display/page/popup/vphonefavoritedelpop.h"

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
#include "display/page/phone_setup/veditfavoritepage.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xb7;
const uint8_t kSlot = 0x2b;
const unsigned kLineTextIds[6] = {0x97a, 0x97b, 0x97c, 0x97d, 0x97e, 0x97f};

} // namespace

// 0x001854e8 scr_popup_confirm_phone_favorite_del_event_handler
unsigned VPhoneFavoriteDelPop::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    VDisplayProxy* display = VDisplayProxy::Instance();
    if (MediaPopupKeyCloses(kPopupKeysCommon, key, state, VPowerProxy::Instance()->GetPlatformType())) {
        display->ForceClosePage(kSlot);
    }
    return display->ReleasePopupHardKey(key, *VPageManager::Instance());
}

// 0x0018615c VPhoneFavoriteDelPop::VPhoneFavoriteDelPop
VPhoneFavoriteDelPop::VPhoneFavoriteDelPop()
    : m_fav_slot(0), m_backgroundline(0), m_background(0), m_btnDelete(0), m_btnCancel(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x401024a7, 0, 0, 800, 0xbc, 3);
    if (m_background) m_background->SetSize(800, 0xbc);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x401024a8, 0x4e, 0x3c, 0x283, 3, 0);
    if (m_backgroundline) m_backgroundline->SetY(0x3c);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x401024a9, 0x4f, 0x3f, 0x149, 0x45, 1);
    if (m_btnCancel) {
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    m_btnDelete = ControlCreator::CreateButton(this, kScreen, 0x401024af, 0x198, 0x3f, 0x149, 0x45, 1);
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

// 0x00186a10 VPhoneFavoriteDelPop::~VPhoneFavoriteDelPop
VPhoneFavoriteDelPop::~VPhoneFavoriteDelPop() {}

// 0x00186a94 VPhoneFavoriteDelPop::Start
void VPhoneFavoriteDelPop::Start() {
    VBasePage::Start();
    InitDataToDynamicWare();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
}

void VPhoneFavoriteDelPop::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00186ae4 VPhoneFavoriteDelPop::OnCancelClicked
bool VPhoneFavoriteDelPop::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x00186afc VPhoneFavoriteDelPop::OnDeleteClicked
bool VPhoneFavoriteDelPop::OnDeleteClicked() {
    if (VEditFavoritePage* page = dynamic_cast<VEditFavoritePage*>(VPageManager::Instance()->FindPage(0x64))) {
        m_fav_slot = page->GetDeleteFavSlot();
    }
    if (m_fav_slot >= 1 && m_fav_slot <= 4) {
        VBTProxy::Instance()->OnBTDelOneFavoriteCmd(m_fav_slot);
        m_fav_slot = 0;
    }
    VDisplayProxy::Instance()->ClosePage(kSlot);
    return true;
}

// 0x0018559c VPhoneFavoriteDelPop::InitDataToDynamicWare
void VPhoneFavoriteDelPop::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (m_lines[i]) m_lines[i]->SetText("", 0);
    }
    if (m_btnCancel) {
        m_btnCancel->SetVisibility(true);
        m_btnCancel->SetText(0, 0x145e0);
    }
    if (m_btnDelete) {
        m_btnDelete->SetVisibility(true);
        m_btnDelete->SetText(0, 0x145ef);
    }
    QString fav_name;
    if (VEditFavoritePage* page = dynamic_cast<VEditFavoritePage*>(VPageManager::Instance()->FindPage(0x64))) {
        m_fav_slot = page->GetDeleteFavSlot();
        fav_name = page->GetDeleteFavName();
    }
    const QByteArray name = fav_name.toUtf8();
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0) {
        if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
        if (m_lines[1]) m_lines[1]->SetText(0x14603);
        if (m_lines[2]) m_lines[2]->SetText(0x1469b);
        if (m_background) m_background->SetSize(800, 0x10c);
        if (m_backgroundline) m_backgroundline->SetY(0x8c);
        if (m_btnDelete) m_btnDelete->SetY(0x8f);
        if (m_btnCancel) m_btnCancel->SetY(0x8f);
    } else if (lang >= 1 && lang <= 4) {
        if (m_lines[0]) m_lines[0]->SetText(name.constData(), 0);
        if (m_lines[1]) m_lines[1]->SetText(0x14603);
        if (m_background) m_background->SetSize(800, 0xe4);
        if (m_backgroundline) m_backgroundline->SetY(100);
        if (m_btnDelete) m_btnDelete->SetY(0x67);
        if (m_btnCancel) m_btnCancel->SetY(0x67);
    }
}
