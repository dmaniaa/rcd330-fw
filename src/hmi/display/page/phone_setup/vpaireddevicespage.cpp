// Stock source: display/page/phone_setup/vpaireddevicespage.cpp
#include "display/page/phone_setup/vpaireddevicespage.h"

#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/controls/controlparts/igdtbutton.h"
#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/staticlist.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vpaireddevicebuttonctrl.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/phone/vphonedata.h"

using STDPlusLogicalControlLibrary::CompositeItem;
using STDPlusLogicalControlLibrary::IgdtButton;
using STDPlusLogicalControlLibrary::IgdtImageItem;
using STDPlusLogicalControlLibrary::IgdtTextItem;
using STDPlusLogicalControlLibrary::ItemContainer;
using STDPlusLogicalControlLibrary::StaticList;
using STDPlusLogicalControlLibrary::VPairedDeviceButtonCtrl;

namespace {

const uint8_t kScreen = 0x67;
const uint32_t kTextColorNormal = 0xff1a1a1au;
const uint32_t kTextColorDisabled = 0x66666666u;
const uint32_t kTintTags[] = {
    0x42104b2e, 0x42104b2f, 0x42104b30,
    0x42104b3a, 0x42104b3b, 0x42104b4e, 0x42104b4f, 0x42104b62, 0x42104b63,
    0x42104b76, 0x42104b77, 0x42104b8a, 0x42104b8b,
    0x42104b95, 0x42104b96, 0x42104b97, 0x42104b98, 0x42104b99, 0x42104b9a, 0x42104b9b, 0x42104b9c, 0x42104b9d
};

struct PairedRowSpec {
    uint32_t container;
    uint32_t pro;
    uint32_t del;
    uint32_t phone;
    uint32_t phone_glow;
    uint32_t audio;
    uint32_t audio_glow;
};

const PairedRowSpec kRowSpecs[5] = {
    {0x40101faf, 0x40101fb0, 0x40101fb7, 0x3001257, 0x3001259, 0x3001256, 0x3001258},
    {0x40101fbd, 0x40101fbe, 0x40101fc8, 0x3001261, 0x3001263, 0x3001260, 0x3001262},
    {0x40101fce, 0x40101fcf, 0x40101fd9, 0x300126b, 0x300126d, 0x300126a, 0x300126c},
    {0x40101fdf, 0x40101fe0, 0x40101fea, 0x3001275, 0x3001277, 0x3001274, 0x3001276},
    {0x40101ff0, 0x40101ff1, 0x40101ffb, 0x300127f, 0x3001281, 0x300127e, 0x3001280}
};

} // namespace

// 0x0012d180 VPairedDevicesPage::IgdtKeyHandler
unsigned VPairedDevicesPage::IgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const int key = ev->code >> 8;
    const int state = ev->code & 0xf;
    if (key == 7) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScreen)) page->RREUpHandler();
        return hmi_wrapper_igdt_release_key(7) ? 1 : 0;
    }
    if (key == 8) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScreen)) page->RREDnHandler();
        return hmi_wrapper_igdt_release_key(8) ? 1 : 0;
    }
    if (key == 6) {
        if (VBasePage* page = VPageManager::Instance()->FindPage(kScreen)) page->RREPushHandler(state);
        return hmi_wrapper_igdt_release_key(6) ? 1 : 0;
    }
    return 0;
}

// 0x0012e76c VPairedDevicesPage::VPairedDevicesPage
VPairedDevicesPage::VPairedDevicesPage()
    : m_btn_del_all(0),
      m_btn_search(0),
      m_state_dyn(0),
      m_list(0),
      m_delete_index(-1),
      m_selected_device_id(0) {
    for (int i = 0; i < 5; ++i) m_rows[i] = 0;
    const uint32_t tint = PhoneThemeTint();
    for (size_t i = 0; i < sizeof(kTintTags) / sizeof(kTintTags[0]); ++i) hmi_wrapper_igdt_set_color(kTintTags[i], tint);

    ControlCreator::CreateComposite(this, kScreen, 0x40101fad, 0, 61, 800, 12, 1);
    m_btn_del_all = ControlCreator::CreateButton(this, kScreen, 0x40101fa7, 469, 1, 250, 61, 1);
    if (m_btn_del_all) {
        if (IgdtTextItem* t = m_btn_del_all->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
        connect(m_btn_del_all, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnDelButton(Item*, int32_t, int32_t, int32_t)));
    }
    m_btn_search = ControlCreator::CreateButton(this, kScreen, 0x40101fa1, 629, 1, 90, 61, 1);
    if (m_btn_search) {
        connect(m_btn_search, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnSearchButton(Item*, int32_t, int32_t, int32_t)));
    }
    ControlCreator::CreateComposite(this, kScreen, 0x40102002, 2, 63, 798, 415, 3);
    IgdtButton* back = ControlCreator::CreateButton(this, kScreen, 0x40101f9b, 719, 1, 61, 61, 1);
    if (back) {
        connect(back, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this,
                SLOT(OnBackButton(Item*, int32_t, int32_t, int32_t)));
    }
    m_state_dyn = ControlCreator::CreateDynamicItem(kScreen, 0x1000b46);
    if (m_state_dyn) AddChild(m_state_dyn);

    static const char* const kDelSlots[5] = {
        SLOT(OnItem1DelButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem2DelButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem3DelButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem4DelButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem5DelButton(Item*, int32_t, int32_t, int32_t))
    };
    static const char* const kProSlots[5] = {
        SLOT(OnItem1ProButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem2ProButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem3ProButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem4ProButton(Item*, int32_t, int32_t, int32_t)),
        SLOT(OnItem5ProButton(Item*, int32_t, int32_t, int32_t))
    };

    CompositeItem* cursor = ControlCreator::CreateComposite(this, kScreen, 0x40102001, 22, 63, 758, 71, 3);
    ItemContainer items;
    for (int i = 0; i < 5; ++i) {
        const int32_t y = 63 + i * 68;
        const PairedRowSpec& s = kRowSpecs[i];
        IgdtButton* pro = ControlCreator::CreateButton(kScreen, s.pro, 22, y, 663, 71, 1);
        IgdtButton* del = ControlCreator::CreateButton(kScreen, s.del, 685, y, 95, 71, 1);
        if (pro) {
            pro->SetTextColor(kTextColorNormal, kTextColorDisabled);
            if (IgdtTextItem* t = pro->GetTextItem(0)) t->SetGlowIds(0x421002c0, 0x421002c1, 0x421002c2);
            connect(pro, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kProSlots[i]);
        }
        if (del) {
            connect(del, SIGNAL(SigClicked(Item*, int32_t, int32_t, int32_t)), this, kDelSlots[i]);
        }
        IgdtImageItem* phone = ControlCreator::CreateImage(kScreen, s.phone);
        IgdtImageItem* phone_glow = ControlCreator::CreateImage(kScreen, s.phone_glow);
        IgdtImageItem* audio = ControlCreator::CreateImage(kScreen, s.audio);
        IgdtImageItem* audio_glow = ControlCreator::CreateImage(kScreen, s.audio_glow);
        VPairedDeviceButtonCtrl* row = new VPairedDeviceButtonCtrl(
            22, y, 758, 71, pro, del, phone, phone_glow, audio, audio_glow, 0, s.container);
        row->SetCursor(cursor);
        m_rows[i] = row;
        items.push_back(row);
    }

    m_list = new StaticList(22, 63, 758, 411, items, 0, 0x40101fae, 0, 68, -3);
    AddChild(m_list);
}

// 0x0012d370 VPairedDevicesPage::~VPairedDevicesPage
VPairedDevicesPage::~VPairedDevicesPage() {}

// 0x0012e4b0 VPairedDevicesPage::InitDataToDynamicWare
void VPairedDevicesPage::InitDataToDynamicWare() {
    const int lang = VDisplayProxy::Instance()->GetLanguage();
    hmi_wrapper_igdt_set_text_id(0x6b4, 0x189f);
    hmi_wrapper_igdt_set_text_id(0x6bb, 0x18d8);
    hmi_wrapper_igdt_set_text_id(0x6bc, 0x1983);
    hmi_wrapper_igdt_set_text_id(0x6bd, 0x1a43);
    hmi_wrapper_igdt_set_text_id(0x6be, 0x1b29);
    if (lang != 1) hmi_wrapper_igdt_set_text_id(0x6bf, 0x1c01);
    if (lang == 0) hmi_wrapper_igdt_set_text_id(0x6c0, 0x1cbc);
    UpdateListData();
}

// 0x0012e5f4 VPairedDevicesPage::Start
void VPairedDevicesPage::Start() {
    SetScreenId(kScreen);
    VBTProxy::Instance()->RequestPairedDevices();
    InitDataToDynamicWare();
    if (m_list && !m_devices.empty()) m_list->TakeCursor();
    VBasePage::Start();
}

// 0x0012d3f4 VPairedDevicesPage::End
void VPairedDevicesPage::Stop() {
    VBasePage::Stop();
}

// 0x0012d410 VPairedDevicesPage::PopFront
void VPairedDevicesPage::Resume() {
    VBasePage::Resume();
    UpdateListData();
    if (m_list && !m_devices.empty()) m_list->TakeCursor();
}

// Stock 0x0012e428 (VPairedDevicesPage::ReceiveMsg; no decompile export)
void VPairedDevicesPage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && (msg.grp == 0x1f || msg.grp == 0x20) &&
        (msg.sub == 6 || msg.sub == 7 || msg.sub == 8 || msg.sub == 9)) {
        UpdateListData();
    }
}

// Stock 0x0012e74c (VPairedDevicesPage::RemoteKeyEvent; no decompile export)
void VPairedDevicesPage::KeyEvent(uint8_t key, uint8_t state) {
    if (key == 0x18 && state == 1) OnBackButton(0, 0, 0, 0);
}

// Stock 0x0012dccc (VPairedDevicesPage::UpdateListData; no decompile export)
void VPairedDevicesPage::UpdateListData() {
    const BtState state = VBTProxy::Instance()->GetState();
    m_devices = state.paired;
    if (m_devices.size() > 5) m_devices.resize(5);
    const bool empty = m_devices.empty();
    if (m_state_dyn) m_state_dyn->SetDynIndex(empty ? 1 : 0);
    if (m_btn_search) m_btn_search->SetVisibility(empty);
    if (m_btn_del_all) {
        m_btn_del_all->SetVisibility(!empty);
        if (!empty) m_btn_del_all->SetText(0, 0x1886);
    }
    const BtDevice* hfp = state.Connected(kBtProfileHfp);
    const BtDevice* a2dp = state.Connected(kBtProfileA2dp);
    for (int i = 0; i < 5; ++i) {
        if (static_cast<size_t>(i) < m_devices.size()) {
            if (m_list) m_list->RestoreItem(i, true);
            if (VPairedDeviceButtonCtrl* row = m_rows[i]) {
                const BtDevice& dev = m_devices[static_cast<size_t>(i)];
                row->SetText(dev.name.c_str());
                const bool hfp_on = hfp && hfp->id == dev.id;
                const bool a2dp_on = a2dp && a2dp->id == dev.id;
                row->SetImgIndex(VPairedDeviceButtonCtrl::kIconPhone, hfp_on ? 1 : ((dev.services & kBtProfileHfp) ? 0 : 2));
                row->SetImgIndex(VPairedDeviceButtonCtrl::kIconAudio,
                                 a2dp_on ? 1 : ((dev.services & (kBtProfileA2dp | kBtProfileAvrcp)) ? 0 : 2));
            }
        } else if (m_list) {
            m_list->RemoveItem(i, true);
        }
    }
}

void VPairedDevicesPage::OnDeleteRow(int idx) {
    if (VPowerProxy::Instance()->GetECallMuteStatus()) {
        VDisplayProxy::Instance()->ShowPopPage(0xa4);
        return;
    }
    if (idx < 0 || static_cast<size_t>(idx) >= m_devices.size()) return;
    m_delete_index = idx;
    VDisplayProxy::Instance()->ShowPopPage(0x4a);
}

void VPairedDevicesPage::OnProfileRow(int idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= m_devices.size()) return;
    m_selected_device_id = m_devices[static_cast<size_t>(idx)].id;
    VPhoneData::Instance()->SetSelectedDeviceId(m_selected_device_id);
    VDisplayProxy::Instance()->PushPage(0x05);
}

// 0x0012e6f0 VPairedDevicesPage::OnDelButton
void VPairedDevicesPage::OnDelButton(Item*, int32_t, int32_t, int32_t) {
    if (VPowerProxy::Instance()->GetECallMuteStatus()) {
        VDisplayProxy::Instance()->ShowPopPage(0xa4);
        return;
    }
    VDisplayProxy::Instance()->ShowPopPage(0x4b);
}

// 0x0012e724 VPairedDevicesPage::OnSearchButton
void VPairedDevicesPage::OnSearchButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->PushPage(0x07);
}

// 0x0012e738 VPairedDevicesPage::OnBackButton
void VPairedDevicesPage::OnBackButton(Item*, int32_t, int32_t, int32_t) {
    VDisplayProxy::Instance()->RemovePage(kScreen);
}

void VPairedDevicesPage::OnItem1DelButton(Item*, int32_t, int32_t, int32_t) { OnDeleteRow(0); }
void VPairedDevicesPage::OnItem2DelButton(Item*, int32_t, int32_t, int32_t) { OnDeleteRow(1); }
void VPairedDevicesPage::OnItem3DelButton(Item*, int32_t, int32_t, int32_t) { OnDeleteRow(2); }
void VPairedDevicesPage::OnItem4DelButton(Item*, int32_t, int32_t, int32_t) { OnDeleteRow(3); }
void VPairedDevicesPage::OnItem5DelButton(Item*, int32_t, int32_t, int32_t) { OnDeleteRow(4); }

void VPairedDevicesPage::OnItem1ProButton(Item*, int32_t, int32_t, int32_t) { OnProfileRow(0); }
void VPairedDevicesPage::OnItem2ProButton(Item*, int32_t, int32_t, int32_t) { OnProfileRow(1); }
void VPairedDevicesPage::OnItem3ProButton(Item*, int32_t, int32_t, int32_t) { OnProfileRow(2); }
void VPairedDevicesPage::OnItem4ProButton(Item*, int32_t, int32_t, int32_t) { OnProfileRow(3); }
void VPairedDevicesPage::OnItem5ProButton(Item*, int32_t, int32_t, int32_t) { OnProfileRow(4); }
