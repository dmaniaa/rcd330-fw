#include "display/page/system_setup/vsystemsetup_AddSpellerLanpage.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
const int kRegions[] = {4, 2, 3};
}


unsigned VSystemSetupAddSpellerLanPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xe9, ev->code) : 0;
}

// 0x003801fc VSystemSetupAddSpellerLanPage::VSystemSetupAddSpellerLanPage
VSystemSetupAddSpellerLanPage::VSystemSetupAddSpellerLanPage() {
    ControlCreator::CreateComposite(this, 0xe9, 0x401026f3, 0, 0, 800, 480, 3);
    hmi_wrapper_igdt_set_text_id(0xae2, 0x1889d);
    ControlCreator::CreateComposite(this, 0xe9, 0x40102701, 0, 61, 800, 12, 1);
    TintSoundItems(0x4210593c, 3, 0xffd88000);
    IgdtButton* back = new IgdtButton(719, 1, 61, 61, 0x10001d, 0, 0x10001d, 0x1000d5d, 0,
                                      static_cast<IgdtTextItem*>(0), 0, 0);
    AddChild(back);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    CompositeItem* cursor = ControlCreator::CreateComposite(this, 0xe9, 0x40102700, 22, 63, 758, 71, 3);
    TintSoundItems(0x4210592a, 9, 0xffd88000);
    ItemContainer rows;
    const uint32_t tags[] = {0x401026f5, 0x401026f7, 0x401026fd};
    const uint32_t labels[] = {0x1d5, 0x1e3, 0x1c0};
    for (int i = 0; i < 3; ++i) {
        m_rows[i] = ControlCreator::CreateSelectButton(0xe9, tags[i], 22, 63 + 68*i, 758, 71, 1);
        if (!m_rows[i]) continue;
        m_rows[i]->SetCursor(cursor);
        m_rows[i]->SetText(0, labels[i]);
        m_rows[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* text = m_rows[i]->GetTextItem(0)) text->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRowClicked(Item*)));
        rows.push_back(m_rows[i]);
    }
    m_list = new StaticList(22, 63, 758, 275, rows, 0, 0x401026f4, 0x401026ff, 68, -3);
    AddChild(m_list);
    ControlCreator::CreateComposite(this, 0xe9, 0x401026ff, 0, 63, 800, 411, 3);
}

// 0x003800d0 VSystemSetupAddSpellerLanPage::Start
void VSystemSetupAddSpellerLanPage::Start() {
    UpdateData();
    VBasePage::Start();
    m_list->TakeCursor();
}

// 0x0037fd9c VSystemSetupAddSpellerLanPage::UpdateData
void VSystemSetupAddSpellerLanPage::UpdateData() {
    for (int i = 0; i < 3; ++i) {
        if (!m_rows[i]) continue;
        m_rows[i]->SetSelectIndex(VPSSProxy::Instance()->GetSpellerLanguage(i));
        m_rows[i]->SetState(VDisplayProxy::Instance()->GetLanguage() == kRegions[i] ? 2 : 0);
    }
}

// 0x0037fb0c VSystemSetupAddSpellerLanPage::OnRowClicked
void VSystemSetupAddSpellerLanPage::OnRowClicked(Item* item) {
    VPSSProxy* pss = VPSSProxy::Instance();
    for (int i = 0; i < 3; ++i) {
        if (item != m_rows[i] || VDisplayProxy::Instance()->GetLanguage() == kRegions[i]) continue;
        pss->SetSpellerLanguage(i, !pss->GetSpellerLanguage(i));
        UpdateData();
        return;
    }
}

void VSystemSetupAddSpellerLanPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(0xe9);
}
