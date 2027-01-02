// Stock source: display/page/etm/vetmaudiofw.cpp
#include "display/page/etm/vetmaudiofw.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

#include <QtCore/QString>

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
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

const uint8_t kScrEtmAudioFw = 0x2a;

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

} // namespace

// 0x00212130 VETMAudioFwPage::VETMAudioFwPage
VETMAudioFwPage::VETMAudioFwPage()
    : m_list(0),
      m_mic_level_mv(0) {
    SetScreenId(kScrEtmAudioFw);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101c34, 3, tint);
    TintSoundItems(0x42101c2b, 9, tint);

    ItemContainer div_parts;
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x42101c34, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 14, 12, 0x42101c35, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x42101c36, 0));
    AddChild(new CompositeItem(0, 0x3d, 800, 12, 0x40100d4e, 0, 1, div_parts, 0));

    AddChild(new IgdtTextItem(0, 0, 0, 0, 0x44100000u, 0, 0, 0, 0, 0, 0));

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10004b6,
                                          static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(btn_back);

    AddChild(CreateNinePart(0, 0, 0x3f, 800, 0x19b, 0x42101c22));
    CompositeItem* cursor = CreateCursorNinePart(0x40100d4d, 0x16, 0x3f, 0x2f6, 0x47, 0x42101c2b);
    AddChild(cursor);

    static const uint32_t kBtnTags[5] = {
        0x40100d2e, 0x40100d34, 0x40100d3a, 0x40100d40, 0x40100d46
    };
    static const int32_t kBtnY[5] = {0x3f, 0x83, 199, 0x10b, 0x14f};
    static const char* const kLabels[5] = {
        "Mute Pin active",
        "APS active",
        "User mute active",
        "Speed received by GALA",
        "Microphone Input Level",
    };

    ItemContainer items;
    IgdtButton* buttons[5] = {};
    for (int i = 0; i < 5; ++i) {
        buttons[i] = ControlCreator::CreateButton(kScrEtmAudioFw, kBtnTags[i], 0x16, kBtnY[i], 0x2f6, 0x47, 1);
        if (buttons[i]) {
            buttons[i]->SetCursor(cursor);
            items.push_back(buttons[i]);
        }
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100d2d, 0x40100d4c, 0x44, -3);
    AddChild(m_list);

    for (int i = 0; i < 5; ++i) {
        if (!buttons[i]) continue;
        buttons[i]->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = buttons[i]->GetTextItem(0)) t->SetText(QString::fromAscii(kLabels[i]), 0);
    }
}

VETMAudioFwPage::~VETMAudioFwPage() {}

// 0x00211744 VETMAudioFwPage::updateAudioFw
void VETMAudioFwPage::UpdateAudioFw() {
    VAudioProxy* audio = VAudioProxy::Instance();
    VBAPProxy* bap = VBAPProxy::Instance();

    char speed_buf[24];
    EtmFormatGalaSpeedKmh(bap->GetVehicleSpeed(), speed_buf);

    m_mic_level_mv = audio->GetMicInputLevel();
    char mic_buf[24];
    EtmFormatMicLevelMv(m_mic_level_mv, mic_buf);

    // STOCK-QUIRK: row 0 ("Mute Pin active") is hardcoded to "Yes" in 0x00211744.
    hmi_wrapper_igdt_set_text_qstring(0x2d7, QString::fromAscii("Yes"));
    hmi_wrapper_igdt_set_text_qstring(0x2d9, QString::fromAscii(EtmYesNo(bap->GetApsActive())));
    hmi_wrapper_igdt_set_text_qstring(0x2db, QString::fromAscii(EtmYesNo(audio->GetMuteStatus())));
    hmi_wrapper_igdt_set_text_qstring(0x2dd, QString::fromAscii(speed_buf));
    hmi_wrapper_igdt_set_text_qstring(0x2df, QString::fromAscii(mic_buf));
}

// 0x0021201c VETMAudioFwPage::Start
void VETMAudioFwPage::Start() {
    SetActive(true);
    UpdateAudioFw();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x002116a8 (outside Ghidra export): VETMAudioFwPage::Stop
void VETMAudioFwPage::Stop() {
    VBasePage::Stop();
}

// 0x002120c0 VETMAudioFwPage::ReceiveMsg
void VETMAudioFwPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.len < 3) return;
    if (msg.type == kDisplayMsgAudio && msg.grp == 0x3f && (msg.data[0] == 0x04 || msg.data[0] == 0x15)) {
        UpdateAudioFw();
    } else if (msg.type == kDisplayMsgBap && msg.grp == 0xa2 && (msg.sub == 0x00 || msg.sub == 0x02)) {
        UpdateAudioFw();
    }
}

// 0x002115f8 VETMAudioFwPage::OnBtnBackClicked
void VETMAudioFwPage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmAudioFw);
}

// 0x00211544 VETMAudioFwPage::IgdtKeyHandler
unsigned VETMAudioFwPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmAudioFw, ev->code);
}
