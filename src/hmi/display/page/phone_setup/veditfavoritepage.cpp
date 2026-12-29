// Stock source: display/page/phone_setup/veditfavoritepage.cpp
#include "display/page/phone_setup/veditfavoritepage.h"

#include <stdio.h>

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositebackground.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vcallstacklistbuttonctrl.h"
#include "display/controls/controlparts/veditfavoritebuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeBackground;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ImageItemContainer;
using STDPlusLogicalControlLibrary::TextItemContainer;
using STDPlusLogicalControlLibrary::VEditFavoriteButtonCtrl;

namespace {

const uint8_t kScreen = 0x64;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[3] = {0x42104a6e, 0x42104a6f, 0x42104a70};

struct FavTileSpec {
    int32_t x, y;
    int32_t bg_x, bg_y;
    uint32_t bg_tag;
    uint32_t btn_tag, vis_id, touch_id, dyn_id;
    uint32_t img0, img1, glow0, glow1;
    uint32_t txt0, txt1, txt2, txt3;
};

const FavTileSpec kTileSpecs[4] = {
    {236, 105, 236, 105, 0x100738, 0x40101f43, 0x1000b1d, 0x40101f40, 0x1000b1e,
     0x43000284, 0x43000285, 0x43000286, 0x43000287, 0x45100697, 0x45100698, 0x45100699, 0x4510069a},
    {402, 105, 402, 105, 0x10073b, 0x40101f4a, 0x1000b1f, 0x40101f45, 0x1000b20,
     0x43000288, 0x43000289, 0x4300028a, 0x4300028b, 0x4510069b, 0x4510069c, 0x4510069d, 0x4510069e},
    // STOCK-QUIRK: tile 2 background rect is (402, 105) in stock ctor.
    {236, 270, 402, 105, 0x10073d, 0x40101f51, 0x1000b21, 0x40101f4c, 0x1000b22,
     0x4300028c, 0x4300028d, 0x4300028e, 0x4300028f, 0x4510069f, 0x451006a0, 0x451006a1, 0x451006a2},
    {402, 270, 402, 270, 0x10073f, 0x40101f58, 0x1000b23, 0x40101f53, 0x1000b24,
     0x43000290, 0x43000291, 0x43000292, 0x43000293, 0x451006a3, 0x451006a4, 0x451006a5, 0x451006a6}
};

} // namespace

// Stock 0x00130430 (VEditFavoritePage::IgdtKeyHandler; no decompile export)
unsigned VEditFavoritePage::IgdtKeyHandler(const IgdtKeyEvent*) {
    return 0;
}

// 0x001312a0 VEditFavoritePage::VEditFavoritePage
VEditFavoritePage::VEditFavoritePage() : m_del_slot(0), m_btn_del_all(0) {
    for (int i = 0; i < 4; ++i) m_tiles[i] = 0;
    const uint32_t tint = PhoneThemeTint();
    for (int i = 0; i < 3; ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x40101f65, 0, 61, 800, 12, 1);
    m_btn_del_all = ControlCreator::CreateButton(this, kScreen, 0x40101f5f, 469, 1, 250, 61, 1);
    if (m_btn_del_all) {
        m_btn_del_all->SetVisibility(true);
        m_btn_del_all->SetText(0, 0x10a0d);
        if (IgdtTextItem* t = m_btn_del_all->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_del_all, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnDelButton(Item*, int32_t, int32_t, int32_t)));
    }
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40101f59, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }

    for (int i = 0; i < 4; ++i) {
        const FavTileSpec& s = kTileSpecs[i];
        CompositeBackground* bg = ControlCreator::CreateCompositeBackground(kScreen, s.bg_tag, s.bg_x, s.bg_y, 163, 163, 3);
        TextItemContainer texts;
        IgdtTextItem* t0 = ControlCreator::CreateText(kScreen, s.txt0);
        IgdtTextItem* t1 = ControlCreator::CreateText(kScreen, s.txt1);
        IgdtTextItem* t2 = ControlCreator::CreateText(kScreen, s.txt2);
        IgdtTextItem* t3 = ControlCreator::CreateText(kScreen, s.txt3);
        if (t0) t0->SetGlowIds(0x4210492c, 0x4210492d, 0x4210492e);
        if (t1) t1->SetGlowIds(0x4210492f, 0x42104930, 0x42104931);
        if (t2) t2->SetGlowIds(0x42104932, 0x42104933, 0x42104934);
        texts.push_back(t0);
        texts.push_back(t1);
        texts.push_back(t2);
        texts.push_back(t3);
        ImageItemContainer imgs;
        ImageItemContainer glows;
        imgs.push_back(ControlCreator::CreateImage(kScreen, s.img0));
        imgs.push_back(ControlCreator::CreateImage(kScreen, s.img1));
        glows.push_back(ControlCreator::CreateImage(kScreen, s.glow0));
        glows.push_back(ControlCreator::CreateImage(kScreen, s.glow1));
        VEditFavoriteButtonCtrl* tile = new VEditFavoriteButtonCtrl(
            s.x, s.y, 163, 163, s.btn_tag, s.vis_id, s.touch_id, s.dyn_id, bg, texts, imgs, glows, 0);
        tile->SetTextColor(kTextColorNormal, kTextColorDisabled);
        connect(tile, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnClickEditBtn(Item*, int32_t, int32_t, int32_t)));
        AddChild(tile);
        m_tiles[i] = tile;
    }
}

// 0x00130828 VEditFavoritePage::~VEditFavoritePage
VEditFavoritePage::~VEditFavoritePage() {}

// 0x00131234 VEditFavoritePage::InitDataToDynamicWare
void VEditFavoritePage::InitDataToDynamicWare() {
    hmi_wrapper_igdt_set_text_id(0x6a6, 0x10dbb);
    UpdatePreset();
}

// 0x00131278 VEditFavoritePage::Start
void VEditFavoritePage::Start() {
    SetScreenId(kScreen);
    InitDataToDynamicWare();
    VBasePage::Start();
}

// 0x0013090c VEditFavoritePage::End
void VEditFavoritePage::Stop() {
    VBasePage::Stop();
}

// 0x0013119c VEditFavoritePage::ReceiveMsg
void VEditFavoritePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt || (msg.grp != 0x1f && msg.grp != 0x20)) return;
    if (msg.sub == 8 && !VBTProxy::Instance()->GetState().Connected(kBtProfileHfp)) {
        const uint8_t pwr = VPowerProxy::Instance()->GetPowerState();
        if (pwr == 3 || pwr == 6 || pwr == 0x0c) VDisplayProxy::Instance()->ForceShowScreen(0x63);
    } else if (msg.sub == 0x3a) {
        UpdatePreset();
    }
}

// Stock 0x00130954 (VEditFavoritePage::RemoteKeyEvent; no decompile export)
void VEditFavoritePage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// Stock 0x00130974 (VEditFavoritePage::UpdatePreset; no decompile export)
void VEditFavoritePage::UpdatePreset() {
    const BtState state = VBTProxy::Instance()->GetState();
    bool any_occupied = false;
    for (int i = 0; i < 4; ++i) {
        VEditFavoriteButtonCtrl* tile = m_tiles[i];
        if (!tile) continue;
        const BtContact* fav = 0;
        for (size_t j = 0; j < state.favorites.size(); ++j) {
            if (state.favorites[j].index == static_cast<uint16_t>(i + 1)) {
                fav = &state.favorites[j];
                break;
            }
        }
        if (fav && (!fav->name.empty() || !fav->numbers.empty())) {
            any_occupied = true;
            tile->SetImg(0, 0);
            tile->SetImg(1, 0);
            tile->SetText(2, "");
            const QString name = QString::fromUtf8(fav->name.c_str());
            const QString num = fav->numbers.empty() ? QString() : QString::fromUtf8(fav->numbers[0].c_str());
            tile->SetText(name, QString(), num, state.sort_method);
        } else {
            tile->SetImg(0, static_cast<uint32_t>(-1));
            tile->SetImg(1, static_cast<uint32_t>(-1));
            char idx_str[8];
            snprintf(idx_str, sizeof(idx_str), "%d", i + 1);
            tile->SetText(2, idx_str);
            tile->SetText(0, 0x10cff);
            tile->SetText(1, 0x10d1e);
        }
    }
    if (m_btn_del_all) m_btn_del_all->SetState(any_occupied ? 0 : 2);
}

// 0x00130800 VEditFavoritePage::GetDeleteFavSlot
uint8_t VEditFavoritePage::GetDeleteFavSlot() const {
    return (m_del_slot >= 1 && m_del_slot <= 4) ? m_del_slot : 0xff;
}

// 0x00130438 VEditFavoritePage::GetDeleteFavName
QString VEditFavoritePage::GetDeleteFavName() const {
    if (m_del_slot < 1 || m_del_slot > 4) return QString();
    const BtState state = VBTProxy::Instance()->GetState();
    for (size_t j = 0; j < state.favorites.size(); ++j) {
        if (state.favorites[j].index == static_cast<uint16_t>(m_del_slot)) {
            if (!state.favorites[j].name.empty()) {
                return QString::fromUtf8(state.favorites[j].name.c_str());
            }
            if (!state.favorites[j].numbers.empty()) {
                return QString::fromUtf8(state.favorites[j].numbers[0].c_str());
            }
            break;
        }
    }
    return QString();
}

// 0x0013092c VEditFavoritePage::OnDelButton
void VEditFavoritePage::OnDelButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->ShowPopPage(0x2c);
}

// 0x00130940 VEditFavoritePage::OnBackButton
void VEditFavoritePage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

// 0x001334fc VEditFavoritePage::OnClickEditBtn
void VEditFavoritePage::OnClickEditBtn(Item* item, int32_t, int32_t, int32_t) {
    int slot = 0;
    for (int i = 0; i < 4; ++i) {
        if (m_tiles[i] == item) {
            slot = i + 1;
            break;
        }
    }
    if (!slot) return;
    const BtState state = VBTProxy::Instance()->GetState();
    for (size_t j = 0; j < state.favorites.size(); ++j) {
        if (state.favorites[j].index == static_cast<uint16_t>(slot) &&
            (!state.favorites[j].name.empty() || !state.favorites[j].numbers.empty())) {
            m_del_slot = static_cast<uint8_t>(slot);
            VDisplayProxy::Instance()->ShowPopPage(0x2b);
            return;
        }
    }
    VPhoneData::Instance()->SetFavoriteEditMode(true, slot);
    VDisplayProxy::Instance()->PushPage(VPhoneData::Instance()->GetPhoneContactPageId());
}
