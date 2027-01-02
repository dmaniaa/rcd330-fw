// Stock source: display/page/etm/vetmhwmicrophone.cpp
#include "display/page/etm/vetmhwmicrophone.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"

#include <QtCore/QString>

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmHwMicrophone = 0x35;

CompositeItem* CreateMicMask() {
    static const int32_t kX[9] = {0, 8, 0x20, 0, 8, 0x20, 0, 8, 0x20};
    static const int32_t kY[9] = {0x3f, 0x3f, 0x3f, 0x49, 0x49, 0x49, 0x58, 0x58, 0x58};
    static const int32_t kW[9] = {8, 0x18, 8, 8, 0x18, 8, 8, 0x18, 8};
    static const int32_t kH[9] = {10, 10, 10, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f};
    ItemContainer parts;
    for (int i = 0; i < 9; ++i) {
        parts.push_back(new IgdtImageItem(kX[i], kY[i], kW[i], kH[i], 0x42101f88u + i, 0));
    }
    return new CompositeItem(0, 0x3f, 800, 0x19b, 0, 0, 3, parts, 0);
}

} // namespace

// 0x00248554 VETMHwMicrophonePage::VETMHwMicrophonePage
VETMHwMicrophonePage::VETMHwMicrophonePage()
    : m_btn_item1(0),
      m_list(0) {
    SetScreenId(kScrEtmHwMicrophone);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101f9d, 3, tint);
    TintSoundItems(0x42101f91, 9, tint);

    ControlCreator::CreateComposite(this, kScrEtmHwMicrophone, 0x40100f17, 0, 0, 800, 0x1e0, 3);

    IgdtTextItem* title = new IgdtTextItem(0x33e);
    title->SetText("Microphones", 0);
    AddChild(title);

    ItemContainer div_parts;
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 0x0c, 0x42101f9d, 0));
    div_parts.push_back(new IgdtImageItem(8, 0x3d, 0x0e, 0x0c, 0x42101f9e, 0));
    div_parts.push_back(new IgdtImageItem(0x16, 0x3d, 8, 0x0c, 0x42101f9f, 0));
    AddChild(new CompositeItem(0, 0x3d, 800, 0x0c, 0x40100f33, 0, 1, div_parts, 0));

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0x10001d, 0, 0x10001d, 0x1000559,
                                          static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
            this, SLOT(OnBtnBackClicked()));
    AddChild(btn_back);

    AddChild(CreateMicMask());

    ItemContainer items;
    m_btn_item1 = ControlCreator::CreateButton(kScrEtmHwMicrophone, 0x40100f19, 0x16, 0x3f, 0x2f6, 0x47, 1);
    IgdtButton* item2 = ControlCreator::CreateButton(kScrEtmHwMicrophone, 0x40100f1e, 0x16, 0x83, 0x2f6, 0x47, 1);
    IgdtButton* item3 = ControlCreator::CreateButton(kScrEtmHwMicrophone, 0x40100f23, 0x16, 199, 0x2f6, 0x47, 1);
    IgdtButton* item4 = ControlCreator::CreateButton(kScrEtmHwMicrophone, 0x40100f2b, 0x16, 0x10b, 0x2f6, 0x47, 1);
    if (m_btn_item1) {
        m_btn_item1->SetText(0, "Microphone1");
        m_btn_item1->SetTextColor(0xff1a1a1a, 0x66666666);
        UpdateMicLevel();
        items.push_back(m_btn_item1);
    }
    if (item2) items.push_back(item2);
    if (item3) items.push_back(item3);
    if (item4) items.push_back(item4);

    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmHwMicrophone, 0x40100f32, 0x16, 0x3f, 0x2f6, 0x47, 3);
    for (size_t i = 0; i < items.size(); ++i) {
        if (IgdtButton* b = dynamic_cast<IgdtButton*>(items[i])) b->SetCursor(cursor);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x113, items, 0, 0x40100f18, 0x40100f31, 0x44, -3);
    AddChild(m_list);
    if (m_list) {
        m_list->RemoveItem(1, true);
        m_list->RemoveItem(2, true);
        m_list->RemoveItem(3, true);
    }
}

VETMHwMicrophonePage::~VETMHwMicrophonePage() {}

void VETMHwMicrophonePage::UpdateMicLevel() {
    if (!m_btn_item1) return;
    if (IgdtTextItem* t = m_btn_item1->GetTextItem(1)) {
        t->SetText(QString::number(VAudioProxy::Instance()->GetMicInputLevel()) + QString::fromAscii("mV"), 0);
    }
}

// 0x00247f04 VETMHwMicrophonePage::Start
void VETMHwMicrophonePage::Start() {
    SetActive(true);
    VAudioProxy::Instance()->onGetMicLevelCmd(1);
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x00247fbc (outside Ghidra export): VETMHwMicrophonePage::Stop
void VETMHwMicrophonePage::Stop() {
    VBasePage::Stop();
    VAudioProxy::Instance()->onGetMicLevelCmd(0);
}

// 0x002481b0 VETMHwMicrophonePage::ReceiveMsg
void VETMHwMicrophonePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgAudio && msg.grp == 0x3f && msg.len >= 1 && msg.data[0] == 0x15) {
        UpdateMicLevel();
    }
}

// 0x00247fd8 VETMHwMicrophonePage::RREUpHandler
void VETMHwMicrophonePage::RREUpHandler() {
    if (!m_btn_item1) return;
    VBasePage::RREUpHandler();
}

// 0x0024807c VETMHwMicrophonePage::RREDnHandler
void VETMHwMicrophonePage::RREDnHandler() {
    if (!m_btn_item1) return;
    VBasePage::RREDnHandler();
}

// 0x0024811c VETMHwMicrophonePage::RREPushHandler
void VETMHwMicrophonePage::RREPushHandler(int state) {
    (void)state;
}

// VETMHwMicrophonePage::OnBtnBackClicked (stock 0x00247f00, inline RemovePage)
void VETMHwMicrophonePage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmHwMicrophone);
}

// 0x00247dbc VETMHwMicrophonePage::IgdtKeyHandler
unsigned VETMHwMicrophonePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmHwMicrophone, ev->code);
}
