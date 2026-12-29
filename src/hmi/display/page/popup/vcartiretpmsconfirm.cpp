// Stock source: display/page/popup/vcartiretpmsconfirm.cpp
#include "display/page/popup/vcartiretpmsconfirm.h"

#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

using STDPlusLogicalControlLibrary::IgdtTextItem;

namespace {

const uint8_t kScreen = 0xa2;
const unsigned kLineTextIds[6] = {0x8ca, 0x8cb, 0x8cc, 0x8cd, 0x8ce, 0x8cf};

} // namespace

// Stock scr_popup_car_tire_tpms_confirm_event_handler (returns 0).
unsigned VCarTireTpmsConfirmPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    (void)ev;
    return 0;
}

// 0x002857fc VCarTireTpmsConfirmPage::VCarTireTpmsConfirmPage
VCarTireTpmsConfirmPage::VCarTireTpmsConfirmPage()
    : m_backgroundline(0), m_background(0), m_btnCancel(0), m_btnConfirm(0), m_btnHelp(0) {
    m_background = ControlCreator::CreateComposite(this, kScreen, 0x4010231c, 0, 0, 800, 0xbc, 3);
    m_backgroundline = ControlCreator::CreateComposite(this, kScreen, 0x4010231d, 0x4e, 0x3c, 0x283, 3, 0);
    m_btnCancel = ControlCreator::CreateButton(this, kScreen, 0x4010231e, 0x47, 0x39, 0xdb, 0x45, 1);
    m_btnConfirm = ControlCreator::CreateButton(this, kScreen, 0x4010232a, 0x122, 0x39, 0xdb, 0x45, 1);
    m_btnHelp = ControlCreator::CreateButton(this, kScreen, 0x40102324, 0x1fd, 0x39, 0xdb, 0x45, 1);
    if (m_background) m_background->SetSize(800, 0xbc);
    if (m_backgroundline) m_backgroundline->SetRelY(0x3c);
    if (m_btnCancel) {
        if (!m_btnCancel->GetTextItemCount()) m_btnCancel->AddTextItem(new IgdtTextItem(0x8d0));
        if (IgdtTextItem* t = m_btnCancel->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnCancel, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCancelClicked()));
    }
    if (m_btnConfirm) {
        if (!m_btnConfirm->GetTextItemCount()) m_btnConfirm->AddTextItem(new IgdtTextItem(0x8d2));
        if (IgdtTextItem* t = m_btnConfirm->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnConfirm, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnConfirmClicked()));
    }
    if (m_btnHelp) {
        if (!m_btnHelp->GetTextItemCount()) m_btnHelp->AddTextItem(new IgdtTextItem(0x8d1));
        if (IgdtTextItem* t = m_btnHelp->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btnHelp, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, SLOT(OnCHelpClicked()));
    }
    for (int i = 0; i < 6; ++i) {
        m_lines[i] = new IgdtTextItem(kLineTextIds[i]);
        if (m_lines[i]) m_lines[i]->SetText("", 0);
        AddChild(m_lines[i]);
    }
}

// 0x00286188 VCarTireTpmsConfirmPage::~VCarTireTpmsConfirmPage
VCarTireTpmsConfirmPage::~VCarTireTpmsConfirmPage() {}

// 0x0028620c VCarTireTpmsConfirmPage::Start
void VCarTireTpmsConfirmPage::Start() {
    VBasePage::Start();
    hmi_wrapper_igdt_insert_page(kScreen, 0, this);
    InitDataToDynamicWare();
}

void VCarTireTpmsConfirmPage::Stop() {
    VBasePage::Stop();
    hmi_wrapper_igdt_remove_page(kScreen, 0);
}

// 0x00286260 VCarTireTpmsConfirmPage::TouchScreenEvent
void VCarTireTpmsConfirmPage::TouchScreenHandler(int32_t x, int32_t y, int raw_type) {
    if (raw_type != 5 || !IsActive()) return;
    if (static_cast<uint32_t>(x - 0x2a) < 0x2cd && static_cast<uint32_t>(y - 0x7c) < 0x61) {
        return;
    }
    VDisplayProxy::Instance()->ForceClosePage(0x0f);
}

// 0x00285408 VCarTireTpmsConfirmPage::InitDataToDynamicWare
void VCarTireTpmsConfirmPage::InitDataToDynamicWare() {
    for (int i = 0; i < 6; ++i) {
        if (!m_lines[i]) return;
        m_lines[i]->SetText("", 0);
    }
    if (!m_btnCancel || !m_btnConfirm || !m_btnHelp || !m_background || !m_backgroundline) return;
    m_btnConfirm->SetVisibility(true);
    m_btnCancel->SetVisibility(true);
    m_btnHelp->SetVisibility(true);
    m_btnCancel->SetText(0, 0xafa1u);
    m_btnConfirm->SetText(0, 0xafb0u);
    m_btnHelp->SetText(0, 0xafceu);
    m_lines[0]->SetText(0xafddu);
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    if (lang == 0 || lang == 4) {
        m_lines[1]->SetText(0xb077u);
        m_lines[2]->SetText(0xb0fdu);
        m_background->SetSize(800, 0x10c);
        m_backgroundline->SetRelY(0x8c);
        m_btnCancel->SetRelY(0x89);
        m_btnConfirm->SetRelY(0x89);
        m_btnHelp->SetRelY(0x89);
    } else if (lang == 1 || lang == 2 || lang == 3) {
        m_background->SetSize(800, 0xe4);
        m_backgroundline->SetRelY(100);
        m_btnCancel->SetRelY(0x61);
        m_btnConfirm->SetRelY(0x61);
        m_btnHelp->SetRelY(0x61);
        m_lines[1]->SetText(0xb077u);
    }
}

// 0x002862a4 VCarTireTpmsConfirmPage::OnCancelClicked
void VCarTireTpmsConfirmPage::OnCancelClicked() {
    VDisplayProxy::Instance()->ClosePage(0x0f);
}

// 0x002862bc VCarTireTpmsConfirmPage::OnConfirmClicked
void VCarTireTpmsConfirmPage::OnConfirmClicked() {
    VBAPProxy::Instance()->OnSetBAPTiresConfirm();
    VDisplayProxy::Instance()->ClosePage(0x0f);
}

// 0x002862dc VCarTireTpmsConfirmPage::OnCHelpClicked
void VCarTireTpmsConfirmPage::OnCHelpClicked() {
    VDisplayProxy::Instance()->PushPage(0xa1);
    VDisplayProxy::Instance()->ClosePage(0x0f);
}
