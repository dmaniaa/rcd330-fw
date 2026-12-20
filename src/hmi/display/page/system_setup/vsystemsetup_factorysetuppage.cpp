#include "display/page/system_setup/vsystemsetup_factorysetuppage.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlbase/listelem.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/scrollbarcontrol.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"
#include "service/osal/osal_api.h"

using namespace STDPlusLogicalControlLibrary;

namespace {
const uint32_t kLabels[] = {0x190b1, 0x18ff3, 0x190c0, 0x19069, 0x1909e, 0x1905a, 0x19039, 0x19078, 0x256};

IgdtButton* FactoryButton(uint32_t tag, int x, int y, int width, int height, unsigned text) {
    IgdtButton* b = ControlCreator::CreateButton(0xeb, tag, x, y, width, height, 1);
    if (!b) return 0;
    if (!b->GetTextItemCount()) b->AddTextItem(new IgdtTextItem(text));
    if (IgdtTextItem* t = b->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    return b;
}
}

unsigned VSystemSetup_FactorySetupPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    return ev ? SoundKey(0xeb, ev->code) : 0;
}

// 0x001c9174 VSystemSetup_FactorySetupPage::VSystemSetup_FactorySetupPage
VSystemSetup_FactorySetupPage::VSystemSetup_FactorySetupPage() : m_pending(-1) {
    ControlCreator::CreateComposite(this, 0xeb, 0x40100578, 0, 0, 800, 480, 3);
    m_dialog = ControlCreator::CreateComposite(this, 0xeb, 0x40102736, 0, 0, 800, 268, 3);
    m_separator = ControlCreator::CreateComposite(this, 0xeb, 0x40102737, 78, 140, 643, 3, 0);
    m_cancel = FactoryButton(0x40102738, 71, 137, 329, 69, 0xb0c);
    m_reset = FactoryButton(0x4010273e, 400, 137, 329, 69, 0xb0d);
    if (m_cancel && m_reset) {
        AddChild(m_cancel);
        AddChild(m_reset);
        connect(m_cancel, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnCancelClicked()));
        connect(m_reset, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnResetClicked()));
    }
    ControlCreator::CreateComposite(this, 0xeb, 0x40102734, 0, 61, 800, 12, 1);
    IgdtButton* back = new IgdtButton(719, 1, 61, 61, 0, 0, 0x10001d, 0x1000d6f, 0,
                                      static_cast<IgdtTextItem*>(0), 0, 0);
    AddChild(back);
    connect(back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    CompositeItem* cursor = ControlCreator::CreateComposite(this, 0xeb, 0x40100ad2, 22, 131, 685, 71, 3);
    TintSoundItems(0x421015a4, 9);
    ItemContainer rows;
    const uint32_t tags[] = {0x40102708, 0x40102709, 0x4010270f, 0x40102710, 0x40102716,
                             0x4010271c, 0x40102722, 0x40102728, 0x4010272e};
    for (int i = 0; i < 9; ++i) {
        const int y = 63 + 68 * i;
        m_rows[i] = 0;
        if (i == 0 || i == 2) {
            IgdtTextItem* title = new IgdtTextItem(22, y, 685, 71, 0xaff + i, 0, 0, 0, 0, 0x45100af8 + i, tags[i]);
            title->SetText(kLabels[i]);
            rows.push_back(new ListElem(title, 10));
            continue;
        }
        m_rows[i] = FactoryButton(tags[i], 22, y, 685, 71, 0xaff + i);
        if (!m_rows[i]) continue;
        m_rows[i]->SetCursor(cursor);
        m_rows[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        connect(m_rows[i], SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnRowClicked(Item*)));
        rows.push_back(m_rows[i]);
    }
    m_list = new StaticList(22, 63, 758, 411, rows, Scrollbar::CreateDefault(), 0x40102707, 0x40100ad1, 68, -3);
    AddChild(m_list);
}

// 0x001c8a64 VSystemSetup_FactorySetupPage::Start
void VSystemSetup_FactorySetupPage::Start() {
    VBasePage::Start();
    UpdateData();
    m_list->TakeCursor();
}

void VSystemSetup_FactorySetupPage::Resume() {
    VBasePage::Resume();
    UpdateData();
    m_list->TakeCursor();
}

// 0x001c7fd8 VSystemSetup_FactorySetupPage::UpdateData
void VSystemSetup_FactorySetupPage::UpdateData() {
    CloseFactoryPopup();
    hmi_wrapper_igdt_set_text_id(0xb08, 0x190cf);
    hmi_wrapper_igdt_set_text_id(0xaff, kLabels[0]);
    hmi_wrapper_igdt_set_text_id(0xb01, kLabels[2]);
    for (int i = 0; i < 9; ++i) {
        if (!m_rows[i]) continue;
        m_rows[i]->SetText(0, kLabels[i]);
        m_rows[i]->SetState(VPSSProxy::Instance()->FactoryResetAvailableNow(i) ? 0 : 2);
    }
    if (m_cancel) m_cancel->SetText(0, 0xa1a5);
    if (m_reset) m_reset->SetText(0, 0xa1b4);
    m_list->RestoreAllItems(false);
    if (!VBTProxy::Instance()->IsPhoneFunctionAvailable()) m_list->RemoveItem(7, false);
    VAppConnectProxy* app = VAppConnectProxy::Instance();
    if (app->GetRegionMode() && !app->IsCoded()) m_list->RemoveItem(8, false);
    m_list->UpdateList();
}

// 0x001c8a9c VSystemSetup_FactorySetupPage::ReceiveMsg
void VSystemSetup_FactorySetupPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if ((msg.type == 0xe && msg.grp == 1) ||
        (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 9))
        UpdateData();
}

void VSystemSetup_FactorySetupPage::OnRowClicked(Item* item) {
    if (m_pending != -1) return;
    for (int i = 1; i < 9; ++i)
        if (item && item == m_rows[i] && VPSSProxy::Instance()->FactoryResetAvailableNow(i)) ShowFactoryPopup(i);
}

// 0x001c7530 VSystemSetup_FactorySetupPage::ShowFactoryPopup
void VSystemSetup_FactorySetupPage::ShowFactoryPopup(int row) {
    if (!m_cancel || !m_reset || !m_dialog || !m_separator) return;
    m_pending = row;
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    const bool three = row != 1 && lang == 4;
    const bool single = row == 1 && lang == 3;
    hmi_wrapper_igdt_set_text_id(0xb09, row == 1 ? 0x18f04 : 0x18e75);
    if (row == 1) {
        if (single) hmi_wrapper_igdt_set_text_utf8(0xb0a, "");
        else hmi_wrapper_igdt_set_text_id(0xb0a, 0x18f92);
        hmi_wrapper_igdt_set_text_utf8(0xb0b, "");
    } else if (three) {
        hmi_wrapper_igdt_set_text_id(0xb0a, 0x18eb9);
        hmi_wrapper_igdt_set_text_arg_ids(0xb0b, 0x18efd, kLabels[row]);
    } else {
        hmi_wrapper_igdt_set_text_arg_ids(0xb0a, 0x18eb9, kLabels[row]);
        hmi_wrapper_igdt_set_text_utf8(0xb0b, "");
    }
    const int offset = three ? 0 : single ? -80 : -40;
    m_dialog->SetY(offset);
    m_separator->SetY(140 + offset);
    m_cancel->SetY(137 + offset);
    m_reset->SetY(137 + offset);
    hmi_wrapper_igdt_set_branch(0x1000d70, 1);
}

// 0x001c8ea4 VSystemSetup_FactorySetupPage::RREUpHandler
void VSystemSetup_FactorySetupPage::RREUpHandler() {
    if (m_pending == -1) VBasePage::RREUpHandler();
}

// 0x001c8f5c VSystemSetup_FactorySetupPage::RREDnHandler
void VSystemSetup_FactorySetupPage::RREDnHandler() {
    if (m_pending == -1) VBasePage::RREDnHandler();
}

// Stock 0x001c9014 has no decompile export.
void VSystemSetup_FactorySetupPage::RREPushHandler(int state) {
    if (m_pending == -1) VBasePage::RREPushHandler(state);
}

// Block touch-through while the confirmation covers the list.
bool VSystemSetup_FactorySetupPage::DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev) {
    if (m_pending != -1 && tag != m_cancel->GetTouchId() && tag != m_reset->GetTouchId()) return true;
    return VBasePage::DispatchIgdtTouch(tag, ev);
}

// 0x001c74b4 VSystemSetup_FactorySetupPage::CloseFactoryPopup
void VSystemSetup_FactorySetupPage::CloseFactoryPopup() {
    m_pending = -1;
    hmi_wrapper_igdt_set_branch(0x1000d70, 0);
}

// 0x001c775c VSystemSetup_FactorySetupPage::OnBtnBackClicked
void VSystemSetup_FactorySetupPage::OnBtnBackClicked() {
    if (m_pending != -1) CloseFactoryPopup();
    else VDisplayProxy::Instance()->RemovePage(0xeb);
}

void VSystemSetup_FactorySetupPage::OnCancelClicked() {
    CloseFactoryPopup();
    m_list->TakeCursor();
}

// 0x001c796c VSystemSetup_FactorySetupPage::OnResetClicked
void VSystemSetup_FactorySetupPage::OnResetClicked() {
    // DEVIATION: stock reads the cursor even after closing the popup. Consume
    // the confirmation once so a queued second tap cannot repeat a reset.
    const int row = m_pending;
    CloseFactoryPopup();
    if (row != -1 && !VPSSProxy::Instance()->ResetFactoryCategory(row))
        log_simple("ERROR", "Factory reset stopped at category %d", row);
    m_list->TakeCursor();
}
