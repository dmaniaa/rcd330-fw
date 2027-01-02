// Stock source: display/page/etm/vetmaudiovolume.cpp
#include "display/page/etm/vetmaudiovolume.h"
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
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/sound/vsoundsetupdata.h"

using namespace STDPlusLogicalControlLibrary;

namespace {

const uint8_t kScrEtmAudioVolume = 0x2c;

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

// 0x0020d500 VETMAudioVolumePage::VETMAudioVolumePage
VETMAudioVolumePage::VETMAudioVolumePage()
    : m_list(0) {
    SetScreenId(kScrEtmAudioVolume);
    const uint32_t tint = EtmProjectionThemeColor(
        VAppConnectProxy::Instance()->GetRegionMode(),
        VPowerProxy::Instance()->GetPlatformType());
    TintSoundItems(0x42101c9b, 3, tint);
    TintSoundItems(0x42101c92, 9, tint);

    ItemContainer div_parts;
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x42101c9b, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 14, 12, 0x42101c9c, 0));
    div_parts.push_back(new IgdtImageItem(0, 0x3d, 8, 12, 0x42101c9d, 0));
    AddChild(new CompositeItem(0, 0x3d, 800, 12, 0x40100d78, 0, 1, div_parts, 0));

    AddChild(new IgdtTextItem(0, 0, 0, 0, 0x44100002u, 0, 0, 0, 0, 0, 0));

    IgdtButton* btn_back = new IgdtButton(0x2cf, 1, 0x3d, 0x3d, 0, 0, 0x10001d, 0x10004c4,
                                          static_cast<ButtonBackground*>(0), static_cast<IgdtTextItem*>(0), 0, 0);
    connect(btn_back, SIGNAL(SigClicked(Item*,int32_t,int32_t,int32_t)), this, SLOT(OnBtnBackClicked()));
    AddChild(btn_back);

    AddChild(CreateNinePart(0, 0, 0x3f, 800, 0x19b, 0x42101c89));
    CompositeItem* cursor = CreateCursorNinePart(0x40100d77, 0x16, 0x3f, 0x2f6, 0x47, 0x42101c92);
    AddChild(cursor);

    ItemContainer items;
    IgdtButton* btn_media = ControlCreator::CreateButton(kScrEtmAudioVolume, 0x40100d6a, 0x16, 0x3f, 0x2f6, 0x47, 1);
    IgdtButton* btn_phone = ControlCreator::CreateButton(kScrEtmAudioVolume, 0x40100d70, 0x16, 0x83, 0x2f6, 0x47, 1);
    if (btn_media) {
        btn_media->SetCursor(cursor);
        items.push_back(btn_media);
    }
    if (btn_phone) {
        btn_phone->SetCursor(cursor);
        items.push_back(btn_phone);
    }

    m_list = new StaticList(0x16, 0x3f, 0x2f6, 0x19b, items, 0, 0x40100d69, 0x40100d76, 0x44, -3);
    AddChild(m_list);

    if (btn_media) {
        btn_media->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_media->GetTextItem(0)) t->SetText(QString::fromAscii("Media Source:"), 0);
    }
    if (btn_phone) {
        btn_phone->SetTextColor(0xff1a1a1a, 0x66666666);
        if (IgdtTextItem* t = btn_phone->GetTextItem(0)) t->SetText(QString::fromAscii("Phone(Ringtone):"), 0);
    }
}

VETMAudioVolumePage::~VETMAudioVolumePage() {}

// 0x0020d32c VETMAudioVolumePage::updateVolume
void VETMAudioVolumePage::UpdateVolume() {
    VAudioProxy* audio = VAudioProxy::Instance();
    hmi_wrapper_igdt_set_text_qstring(0x2e5, QString::number(audio->GetMediaVolume()));
    hmi_wrapper_igdt_set_text_qstring(0x2e7, QString::number(audio->GetPhoneVolume()));
}

// 0x0020d41c VETMAudioVolumePage::Start
void VETMAudioVolumePage::Start() {
    SetActive(true);
    UpdateVolume();
    if (m_list) m_list->TakeCursor();
    VBasePage::Start();
}

// Vtable slot 0x9c at 0x0020d28c (outside Ghidra export): VETMAudioVolumePage::Stop
void VETMAudioVolumePage::Stop() {
    VBasePage::Stop();
}

// 0x0020d4bc VETMAudioVolumePage::ReceiveMsg
void VETMAudioVolumePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgAudio && msg.grp == 0x3f && msg.len >= 3 && msg.data[0] == 0x00) {
        UpdateVolume();
    }
}

// 0x0020d294 VETMAudioVolumePage::OnBtnBackClicked
void VETMAudioVolumePage::OnBtnBackClicked() {
    VDisplayProxy::Instance()->RemovePage(kScrEtmAudioVolume);
}

// 0x0020d128 VETMAudioVolumePage::IgdtKeyHandler
unsigned VETMAudioVolumePage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    return SoundKey(kScrEtmAudioVolume, ev->code);
}
