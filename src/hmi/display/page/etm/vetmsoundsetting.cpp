// Stock source: display/page/etm/vetmsoundsetting.cpp
#include "display/page/etm/vetmsoundsetting.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

#include <QtCore/QString>

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmSoundSetting = 0x3f;

CompositeItem* CreateNinePart(uint32_t tag, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t first_img) {
    static const int32_t kX[9] = {0, 8, 32, 0, 8, 32, 0, 8, 32};
    static const int32_t kY[9] = {0, 0, 0, 10, 10, 10, 25, 25, 25};
    static const int32_t kW[9] = {8, 24, 8, 8, 24, 8, 8, 24, 8};
    static const int32_t kH[9] = {10, 10, 10, 15, 15, 15, 15, 15, 15};
    ItemContainer parts;
    for (int i = 0; i < 9; ++i) {
        parts.push_back(new IgdtImageItem(x + kX[i], y + kY[i], kW[i], kH[i], first_img + i, 0));
    }
    return new CompositeItem(x, y, w, h, tag, 0, 3, parts, tag);
}

CompositeItem* CreateCursorNinePart(uint32_t tag, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t first_img) {
    static const int32_t kX[9] = {0, 10, 38, 0, 10, 38, 0, 10, 38};
    static const int32_t kY[9] = {0, 0, 0, 10, 10, 10, 61, 61, 61};
    static const int32_t kW[9] = {10, 28, 10, 10, 28, 10, 10, 28, 10};
    static const int32_t kH[9] = {10, 10, 10, 51, 51, 51, 10, 10, 10};
    ItemContainer parts;
    for (int i = 0; i < 9; ++i) {
        parts.push_back(new IgdtImageItem(x + kX[i], y + kY[i], kW[i], kH[i], first_img + i, 0));
    }
    return new CompositeItem(x, y, w, h, tag, 0, 3, parts, tag);
}

QString FormatSignedOffset(int raw_value) {
    char buf[16];
    EtmFormatSignedToneOffset(raw_value, buf);
    return QString::fromAscii(buf);
}

} // namespace

// 0x0020faf0 VETMSoundSettingPage::VETMSoundSettingPage
VETMSoundSettingPage::VETMSoundSettingPage()
    : m_list(0) {
    SetScreenId(kScrEtmSoundSetting);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42102219, 3, tint);
    TintSoundItems(0x42102210, 9, tint);

    ItemContainer div_parts;
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x42102219, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 14, 12, 0x4210221a, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x4210221b, 0));
    AddChild(new CompositeItem(0, 0x3d, 800, 12, 0x40101067, 0, 1, div_parts, 0));

    AddChild(new IgdtTextItem(0, 0, 0, 0, 0x44100031u, 0, 0, 0, 0, 0, 0));

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10005ba,
                                          static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(btn_back);

    AddChild(CreateNinePart(0, 0, 0x3f, 800, 0x19b, 0x42102207));
    CompositeItem* cursor = CreateCursorNinePart(0x40101066, 0x16, 0x3f, 0x2f6, 0x47, 0x42102210);
    AddChild(cursor);

    static const uint32_t kBtnTags[6] = {
        0x40101041, 0x40101047, 0x4010104d, 0x40101053, 0x40101059, 0x4010105f
    };
    static const int32_t kBtnY[6] = {0x3f, 0x83, 199, 0x10b, 0x14f, 0x193};
    static const char* const kLabels[6] = {
        "Mid",
        "Trebble",
        "Bass",
        "GALA(gain)",
        "Fader",
        "Balance",
    };

    ItemContainer items;
    IgdtButton* buttons[6] = {};
    for (int i = 0; i < 6; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmSoundSetting, kBtnTags[i], 0x16, kBtnY[i], 0x2f6, 0x47, 1);
        if (buttons[i]) {
            buttons[i]->SetCursor(cursor);
            items.push_back(buttons[i]);
        }
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40101040, 0x40101065, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 6; ++i) {
        if (!buttons[i]) continue;
        buttons[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = buttons[i]->GetTextItem(0)) t->SetText(QString::fromAscii(kLabels[i]), 0);
    }
}

VETMSoundSettingPage::~VETMSoundSettingPage() {}

// 0x0020eb94 VETMSoundSettingPage::updateSoundSetting
void VETMSoundSettingPage::UpdateSoundSetting() {
    VAudioProxy* audio = VAudioProxy::Instance();
    hmi_wrapper_igdt_set_text_qstring(0x371, FormatSignedOffset(audio->GetMiddle()));
    hmi_wrapper_igdt_set_text_qstring(0x373, FormatSignedOffset(audio->GetTreble()));
    hmi_wrapper_igdt_set_text_qstring(0x375, FormatSignedOffset(audio->GetBass()));
    hmi_wrapper_igdt_set_text_qstring(0x377, QString::number(audio->GetGalaLevel()));
    hmi_wrapper_igdt_set_text_qstring(0x379, FormatSignedOffset(audio->GetFader()));
    hmi_wrapper_igdt_set_text_qstring(0x37b, FormatSignedOffset(audio->GetBalance()));
}

// 0x0020fa4c VETMSoundSettingPage::Start
void VETMSoundSettingPage::Start() {
    SetActive(true);
    UpdateSoundSetting();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x0020eaf0 (outside Ghidra export): VETMSoundSettingPage::Stop
void VETMSoundSettingPage::Stop() {
    VBasePage::Stop();
}

// Vtable slot 0x100 at 0x0020eb90 (outside Ghidra export): VETMSoundSettingPage::ReceiveMsg
void VETMSoundSettingPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    (void)msg;
}

// 0x0020ea40 VETMSoundSettingPage::OnBtnBackClicked
void VETMSoundSettingPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmSoundSetting);
}

// 0x0020e98c VETMSoundSettingPage::IgdtKeyHandler
unsigned VETMSoundSettingPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmSoundSetting, ev->code);
}
