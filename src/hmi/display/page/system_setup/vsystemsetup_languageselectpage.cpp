#include "display/page/system_setup/vsystemsetup_languageselectpage.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vselectbuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
const int kRegions[] = {0xff, 1, 0, 4, 2, 3};
}

// 0x00166774 VSystemSetupLanguageSelectPage::IgdtKeyHandler
unsigned VSystemSetupLanguageSelectPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xed, ev->code) : 0;
}

// 0x001695a8 VSystemSetupLanguageSelectPage::VSystemSetupLanguageSelectPage
VSystemSetupLanguageSelectPage::VSystemSetupLanguageSelectPage() {
    ControlCreator::CreateComposite(this, 0xed, 0x4010274f, 0, 0, 800, 480, 3);
    hmi_wrapper_igdt_set_text_id(0xb35, 0x191ef);
    ControlCreator::CreateComposite(this, 0xed, 0x40102776, 0, 61, 800, 12, 1);
    TintSoundItems(0x42105a3b, 3, 0xffd88000);
    IgdtButton* back = new IgdtButton(719, 1, 61, 61, 0x10001d, 0, 0x10001d, 0x1000d83, 0,
                                      static_cast<IgdtTextItem*>(0), 0, 0);
    AddChild(back);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    CompositeItem* cursor = ControlCreator::CreateComposite(this, 0xed, 0x40102775, 22, 63, 758, 71, 3);
    TintSoundItems(0x42105a29, 9, 0xffd88000);
    ItemContainer rows;
    const uint32_t labels[] = {0x1923e, 0x1f2, 0x1c8, 0x1d5, 0x1e3, 0x1c0};
    for (int i = 0; i < 6; ++i) {
        const int y = 63 + i * 68;
        const uint32_t tag = 0x40102750 + i * 6;
        IgdtTextItem* text = new IgdtTextItem(93, y + 7, 663, 48, 0xb2f + i, 2, 0x421002c0,
                                              0x421002c1, 0x421002c2, 0x45100b28 + i, 0);
        CompositeBackground* bg = ControlCreator::CreateCompositeBackground(0xed, tag + 2, 22, y, 758, 71, 1);
        m_rows[i] = new IgdtButton(22, y, 758, 71, tag, 0x1000d77 + 2*i, tag + 1,
                                   0x1000d78 + 2*i, bg, text, cursor, tag);
        m_rows[i]->SetText(0, labels[i]);
        m_rows[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRowClicked(Item*)));
        rows.push_back(m_rows[i]);
    }
    m_list = new StaticList(22, 63, 758, 345, rows, 0, 0x100026, 0x40102774, 68, -3);
    AddChild(m_list);
    ControlCreator::CreateComposite(this, 0xed, 0x40102774, 0, 63, 800, 411, 3);
}

// 0x001670a0 VSystemSetupLanguageSelectPage::Start
void VSystemSetupLanguageSelectPage::Start() {
    UpdateList();
    VBasePage::Start();
    m_list->TakeCursor();
}

// 0x001668c4 VSystemSetupLanguageSelectPage::UpdateList
void VSystemSetupLanguageSelectPage::UpdateList() {
    const bool international = VAppConnectProxy::Instance()->GetRegionMode() == 2;
    const int region = VDisplayProxy::Instance()->GetRegion();
    for (int i = 0; i < 6; ++i) {
        m_rows[i]->SetState(region == kRegions[i] ? 2 : 0);
        if ((i == 0 && VPowerProxy::Instance()->GetPlatformType() == 2) ||
            (i == 1 && international) || (i >= 3 && !international))
            m_list->RemoveItem(i, true);
        else
            m_list->RestoreItem(i, true);
    }
}

// 0x00168b3c VSystemSetupLanguageSelectPage::OnRowClicked
// DEVIATION: share the English handler with Chinese, Automatic, Mexico, Brazil and Russia.
void VSystemSetupLanguageSelectPage::OnRowClicked(Item* item) {
    for (int i = 0; i < 6; ++i) {
        if (item != m_rows[i]) continue;
        VDisplayProxy::Instance()->ApplyRegion(kRegions[i]);
        // 0x1685ec, 0x168094 and 0x167b38 enable the matching keyboard on selection.
        if (i >= 3) VPSSProxy::Instance()->SetSpellerLanguage(i - 3, true);
        if (i != 1) {  // Chinese (0x167268) skips the radio name update.
            VBTProxy* bt = VBTProxy::Instance();
            const BtCommand cmd = BtLanguageNameCommand(bt->GetState().friendly_name,
                                                        VDisplayProxy::Instance()->GetLanguage());
            if (!cmd.empty() && bt->SendCommand(cmd)) {
                VPSSProxy::Instance()->OnSendPSSWriteBTFriendlyNameRequest(&cmd[5], 40);
            }
        }
        UpdateList();
        return;
    }
}

void VSystemSetupLanguageSelectPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(0xed);
}
