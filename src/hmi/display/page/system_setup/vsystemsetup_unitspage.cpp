#include "display/page/system_setup/vsystemsetup_unitspage.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "display/page/system_setup/setup_dropdown.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"
#include <stdio.h>

using namespace STDPlusLogicalControlLibrary;

namespace {
const int kCount[] = {2,2,2,3,4,3};
const uint8_t kCode[][4] = {{0,1},{0,1},{0,1},{0,2,1},{2,3,1,0},{2,0,1}};
const uint32_t kLabels[][4] = {
    {0x1847c,0x1849a},{0x19a5a,0x19a78},{0x207,0x20d},{0x19ada,0x19aee,0x19b32},
    {0x18542,0x18560,0x1857e,0x185c2},{0x18604,0x1862c,0x1b6}
};
}

unsigned VSystemSetup_UnitsPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xf1, ev->code) : 0;
}

void VSystemSetup_UnitsPage::Start() {
    VBasePage::Start();
    UpdateData();
}

void VSystemSetup_UnitsPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == 7 && msg.grp == 0x70 && msg.sub == 1) UpdateData();
    else VBasePage::OnReceiveMsg(msg);
}

void VSystemSetup_UnitsPage::OnBackButton() {
    VDisplayProxy::Instance()->RemovePage(0xf1);
}

// 0x00271f28 VSystemSetup_UnitsPage::VSystemSetup_UnitsPage
VSystemSetup_UnitsPage::VSystemSetup_UnitsPage() {
    ControlCreator::CreateComposite(this,0xf1,0x40102875,0,61,800,12,1);
    TintSoundItems(0x42105c2f,12,0xffd88000);
    IgdtButton* back = new IgdtButton(719,1,61,61,0,0,0x10001d,0x1000583,0,static_cast<IgdtTextItem*>(0),0,0);
    AddChild(back);
    connect(back,SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),this,SLOT(OnBackButton()));
    hmi_wrapper_igdt_set_text_id(0xb71,0x198eb);
    CompositeItem* cursor = ControlCreator::CreateComposite(this,0xf1,0x40102874,22,63,758,71,3);
    const uint32_t labels[] = {0x19800,0x19884,0x198b6,0x19950,0x1981f,0x1984e};
    ItemContainer rows;
    for (int i = 0; i < 6; ++i) {
        m_buttons[i] = ControlCreator::CreateButton(0xf1,0x4010284f+6*i,22,63+68*i,758,71,1);
        if (!m_buttons[i]) continue;
        m_buttons[i]->SetCursor(cursor);
        m_buttons[i]->SetText(0,labels[i]);
        m_buttons[i]->SetTextColor(0xff1a1a1a,0x66666666);
        connect(m_buttons[i],SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),this,SLOT(OnSetupItemClicked(Item*)));
        rows.push_back(m_buttons[i]);
    }
    m_list = new StaticList(22,63,758,411,rows,0,0x4010284e,0x40102873,68,-3);
    AddChild(m_list);
    ControlCreator::CreateComposite(this,0xf1,0x40102873,0,63,800,411,3);
    const uint32_t lists[] = {0x4010287d,0x4010289c,0x401028bb,0x401028da,0x401028fa,0x4010291b};
    const uint32_t cursors[] = {0x40102894,0x401028b3,0x401028d2,0x401028f2,0x40102913,0x40102933};
    for (int i = 0; i < 6; ++i) {
        const uint32_t tags[] = {lists[i]+2,lists[i]+7,lists[i]+13,lists[i]+(i < 3 ? 18 : 19)};
        m_dropdown[i] = SetupDropdown(this,lists[i],cursors[i],0x1000ddd+12*i,tags,kLabels[i],4,m_choice[i],i,labels[i]);
        for (int j = 3; j >= kCount[i]; --j) m_dropdown[i]->ShowItem(j,false);
        AddChild(m_dropdown[i]);
    }
}

// 0x00266874 VSystemSetup_UnitsPage::UpdateData
void VSystemSetup_UnitsPage::UpdateData() {
    for (int i = 0; i < 6; ++i) {
        const int unit = VBAPProxy::Instance()->GetUnit(i);
        for (int j = 0; j < kCount[i]; ++j) {
            if (kCode[i][j] != unit) continue;
            if (m_buttons[i]) m_buttons[i]->SetText(1,kLabels[i][j]);
            m_dropdown[i]->SetActive(j);
        }
    }
}

// 0x00268e4c VSystemSetup_UnitsPage::OnSetupItemClicked
void VSystemSetup_UnitsPage::OnSetupItemClicked(Item* item) {
    for (int i = 0; i < 6; ++i) {
        if (item == m_buttons[i]) {
            m_dropdown[i]->ShowDropDown(!m_dropdown[i]->IsVisible(),i,true);
            return;
        }
        for (int j = 0; j < kCount[i]; ++j) {
            if (item != m_choice[i][j]) continue;
            VBAPProxy::Instance()->SetUnit(i,kCode[i][j]);
            m_dropdown[i]->ShowDropDown(false,j,true);
            UpdateData();
            m_list->TakeCursor();
            return;
        }
    }
}
