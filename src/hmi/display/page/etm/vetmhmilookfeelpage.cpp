// Stock source: display/page/etm/vetmhmilookfeelpage.cpp
#include "display/page/etm/vetmhmilookfeelpage.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"

#include <QtCore/QString>

#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/etm/vetmdata.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmHmiLookFeel = 0x37;

void StyleLookFeelBtn(IgdtButton* btn, const char* label) {
    if (!btn) return;
    btn->SetText(0, label);
    btn->SetTextColor(0xff1a1a1a, 0x66666666);
    if (IgdtTextItem* t = btn->GetTextItem(0)) {
        t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
    }
}

} // namespace

// 0x00229820 VETMHmiLookFeelPage::VETMHmiLookFeelPage
VETMHmiLookFeelPage::VETMHmiLookFeelPage()
    : m_screen_test(0),
      m_brightness(0),
      m_load_pic(0),
      m_list(0),
      m_rre_pushed(0) {
    SetScreenId(kScrEtmHmiLookFeel);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101fcd, 3, tint);
    TintSoundItems(0x42101fc4, 9, tint);

    hmi_wrapper_igdt_set_text_qstring(0x342, QString::fromAscii("HMI Look and Feel"));
    ControlCreator::CreateComposite(this, kScrEtmHmiLookFeel, 0x40100f49, 0, 0x3d, 800, 0x0c, 1);

    m_brightness = ControlCreator::CreateButton(kScrEtmHmiLookFeel, 0x40100f35, 0x16, 0x3f, 0x2f4, 0x47, 1);
    StyleLookFeelBtn(m_brightness, "Brightness");
    if (m_brightness) {
        connect(m_brightness, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnBrightButton()));
    }

    m_screen_test = ControlCreator::CreateButton(kScrEtmHmiLookFeel, 0x40100f3b, 0x16, 0x83, 0x2f4, 0x47, 1);
    StyleLookFeelBtn(m_screen_test, "Touchscreen Test");
    if (m_screen_test) {
        connect(m_screen_test, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnScreenTestButton()));
    }

    m_load_pic = ControlCreator::CreateButton(kScrEtmHmiLookFeel, 0x40100f41, 0x16, 199, 0x2f4, 0x47, 1);
    StyleLookFeelBtn(m_load_pic, "Load picture from SD");
    if (m_load_pic) {
        connect(m_load_pic, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
                this, SLOT(OnLoadPicButton()));
    }

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x1000560,
                                          static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)),
            this, SLOT(OnBackButton()));
    AddChild(btn_back);

    ControlCreator::CreateComposite(this, kScrEtmHmiLookFeel, 0x40100f47, 0, 0x3f, 800, 0x19b, 3);
    CompositeItem* cursor =
        ControlCreator::CreateComposite(this, kScrEtmHmiLookFeel, 0x40100f48, 0x16, 0x3f, 0x2f4, 0x47, 3);

    ItemContainer items;
    if (m_brightness) {
        m_brightness->SetCursor(cursor);
        items.push_back(m_brightness);
    }
    if (m_screen_test) {
        m_screen_test->SetCursor(cursor);
        items.push_back(m_screen_test);
    }
    if (m_load_pic) {
        m_load_pic->SetCursor(cursor);
        items.push_back(m_load_pic);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100f34, 0x40100f47, 0x44, -3);
    if (m_list && VPowerProxy::Instance()->GetPlatformType() == 2) {
        m_list->RemoveItem(0, true);
    }
    AddChild(m_list);
}

VETMHmiLookFeelPage::~VETMHmiLookFeelPage() {}

// 0x002290f8 VETMHmiLookFeelPage::findPictureFromSD
void VETMHmiLookFeelPage::FindPictureFromSD() {
    // TODO(phase3i): read the mounted SD root path from VMediaProxy (0x000d5a8c)
    // once VMediaProxy stores item 0x23 mount strings.
    (void)EtmIsPictureFilename;
}

// VETMHmiLookFeelPage::Start (stock inline)
void VETMHmiLookFeelPage::Start() {
    SetActive(true);
    if (m_list) {
        m_list->UpdateList();
        m_list->TakeCursor();
    }
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x00228b20 (outside Ghidra export): VETMHmiLookFeelPage::Stop
void VETMHmiLookFeelPage::Stop() {
    VBasePage::Stop();
}

// 0x0022944c VETMHmiLookFeelPage::OnBackButton
void VETMHmiLookFeelPage::OnBackButton() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmHmiLookFeel);
}

// 0x00229460 VETMHmiLookFeelPage::OnBrightButton
void VETMHmiLookFeelPage::OnBrightButton() {
    VETMData::Instance()->SetAdjustValueType(5);
    VPowerProxy::Instance()->onSendBrightnessValueToVIP(0xfe);
    VDisplayProxy::Instance()->PushPage(0x4b);
}

// 0x0022948c VETMHmiLookFeelPage::OnScreenTestButton
void VETMHmiLookFeelPage::OnScreenTestButton() {
    VDisplayProxy::Instance()->PushPage(0x46);
}

// 0x002294a0 VETMHmiLookFeelPage::OnLoadPicButton
void VETMHmiLookFeelPage::OnLoadPicButton() {
    VETMData::Instance()->SetEtmHmiPicturePath(QString());
    FindPictureFromSD();
    VDisplayProxy::Instance()->PushPage(0x38);
}

// 0x00229658 VETMHmiLookFeelPage::RREUpHandler
void VETMHmiLookFeelPage::RREUpHandler() {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmHmiLookFeel) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    if (m_list) m_list->RREUpHandler();
}

// 0x002296c8 VETMHmiLookFeelPage::RREDnHandler
void VETMHmiLookFeelPage::RREDnHandler() {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmHmiLookFeel) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    if (m_list) m_list->RREDnHandler();
}

// Vtable slot 0x114 at 0x00229738 (outside Ghidra export): VETMHmiLookFeelPage::RREPushHandler
void VETMHmiLookFeelPage::RREPushHandler(int state) {
    if (!IsActive()) {
        if (!VPageManager::Instance()->IsScreenInStack(kScrEtmHmiLookFeel) ||
            !VDisplayProxy::Instance()->IsPopupStackClear()) {
            return;
        }
    }
    if (state == 3 || state == 5 || state == 7 || state == 9) {
        if (m_list) m_list->RREPushHandler(state);
        m_rre_pushed = 1;
    } else if (m_rre_pushed && (state == 4 || state == 6 || state == 8 || state == 10)) {
        if (m_list) m_list->RREPushHandler(state);
        m_rre_pushed = 0;
    }
}

// 0x002289a4 VETMHmiLookFeelPage::IgdtKeyHandler
unsigned VETMHmiLookFeelPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmHmiLookFeel, ev->code);
}
