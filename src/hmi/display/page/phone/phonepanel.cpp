#include "display/page/phone/phonepanel.h"

#include <algorithm>
#include <string.h>

#include <QtCore/QByteArray>

#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/page/base/pagemanager.h"
#include "display/page/media/media_popup_text.h"
#include "display/page/phone/vphonemainpage.h"

namespace phone {
namespace {

const uint32_t kBackground = 0xff101b2b;
const uint32_t kForeground = 0xfff5f8ff;
const uint32_t kMuted = 0xffaab9cf;
const uint32_t kButton = 0xff223754;
const uint32_t kFocus = 0xff335b8a;

int BluetoothNoticeSlot(uint8_t screen) {
    switch (screen) {
    case kBtSearchInProgress: return 0x42;
    case kBtEnableAudio: return 0x46;
    case kBtPairingInProgress: return 0x4d;
    case kBtIgnitionRequired: return 0x51;
    case kUnableConnectProfile: return 0xa1;
    default: return -1;
    }
}

} // namespace

QString DeviceText(const std::string& value) {
    return QString::fromUtf8(value.c_str());
}

PhonePage::PhonePage(uint8_t screen, bool overlay)
    : m_screen(screen), m_overlay(overlay), m_list_first(0), m_list_pending(false),
      m_pending_profile(0), m_focus(-1), m_press(-1) {
    SetScreenId(screen);
}

void PhonePage::Start() {
    VBTProxy* bt = VBTProxy::Instance();
    if (m_screen == kProfileSelect) {
        m_selected = bt->GetState().remote_device;
    } else if (m_screen == kBtSetup || m_screen == kPaired || m_screen == kSelectPhone) {
        bt->RequestPairedDevices();
    } else if (m_screen == kContactsLoading || m_screen == kRecentLoading) {
        RequestList(0);
    } else if (m_screen == kContacts || m_screen == kRecent) {
        const BtState state = bt->GetState();
        const std::vector<BtContact>& items = m_screen == kContacts ? state.contacts : state.recent;
        if (!items.empty() && items.front().index >= 4) RequestList(0);
    } else if (m_screen == kSearch) {
        bt->StartSearch();
    }
    Refresh();
    VBasePage::Start();
}

void PhonePage::Stop() {
    if (m_screen == kSearch && VBTProxy::Instance()->IsBtSearching()) {
        VBTProxy::Instance()->SendCommand(BtMakeCommand(4));
    }
    VBasePage::Stop();
    IgdtUpdatePanel(m_screen, IgdtPanel());
}

void PhonePage::Resume() {
    VBasePage::Resume();
    m_press = -1;
    Refresh();
}

void PhonePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type != kDisplayMsgBt) return;
    if (msg.sub == 0x0b || msg.sub == 0x1e || msg.sub == 0x28) return;
    if (msg.sub != 0x0a) m_press = -1;
    if ((m_screen == kContacts || m_screen == kContactsLoading) && msg.sub == 0x20) {
        m_list_pending = false;
        if (m_screen == kContactsLoading) VDisplayProxy::Instance()->PushPage(kContacts);
    } else if ((m_screen == kRecent || m_screen == kRecentLoading) && msg.sub == 0x21) {
        m_list_pending = false;
        if (m_screen == kRecentLoading) VDisplayProxy::Instance()->PushPage(kRecent);
    } else if ((msg.grp == 0x1f || msg.grp == 0x20) && msg.sub == 0x4b &&
               m_screen == kSearch && IsActive() && !m_selected.name.empty()) {
        VBTProxy* bt = VBTProxy::Instance();
        const BtDevice remote = bt->GetState().remote_device;
        if (remote.services && memcmp(remote.address, m_selected.address, sizeof(remote.address)) == 0) {
            m_selected.services = remote.services;
            if (bt->GetBtSourcePage() == 0x50) {
                if (remote.services & (kBtProfileAvrcp | kBtProfileA2dp)) ConnectProfile(kBtProfileAvrcp);
            } else if (remote.services & (kBtProfileHfp | kBtProfileAvrcp | kBtProfileA2dp)) {
                VDisplayProxy::Instance()->PushPage(kProfileSelect);
            }
        }
    } else if ((msg.grp == 0x1f || msg.grp == 0x20) && (msg.sub == 6 || msg.sub == 7) && m_pending_profile) {
        const BtState state = VBTProxy::Instance()->GetState();
        const bool audio = m_pending_profile == kBtProfileAvrcp;
        const bool from_search = m_screen == kProfileSelect || m_screen == kSearch;
        uint8_t expected_id = from_search ? 0 : m_selected.id;
        if (from_search) {
            for (size_t i = 0; i < state.paired.size(); ++i) {
                if (memcmp(state.paired[i].address, m_selected.address, sizeof(m_selected.address)) == 0) {
                    expected_id = state.paired[i].id;
                    break;
                }
            }
        }
        if (msg.sub == 7 && msg.len == 0x8e &&
            ((msg.data[0] != 0 && msg.data[0] != 0x80) || msg.data[1] || msg.data[2] || msg.data[3])) {
            if (expected_id && msg.data[8] == expected_id) {
                m_pending_profile = 0;
                VDisplayProxy::Instance()->ShowPopPage(0xa1);
            }
            return;
        }
        const BtDevice* device = state.Connected(audio ? kBtProfileA2dp : kBtProfileHfp);
        if (device && (from_search ?
            memcmp(device->address, m_selected.address, sizeof(device->address)) == 0 :
            device->id == m_selected.id)) {
            m_pending_profile = 0;
            VDisplayProxy* display = VDisplayProxy::Instance();
            display->RemovePage(m_screen);
            if (m_screen == kProfileSelect) display->RemovePage(kSearch);
            if (audio && VBTProxy::Instance()->GetBtSourcePage() == 0x50 && !state.CurrentCall()) {
                VAudioProxy* audio_proxy = VAudioProxy::Instance();
                if (audio_proxy->GetAudioMode() == 8) display->InsertPage(2);
                else audio_proxy->SetAudioMediaChannelForMediaPage(5);
            }
        }
    }
    Refresh();
}

void PhonePage::AddBox(int x, int y, int width, int height, uint32_t fill, uint32_t color,
                       const QString& text, bool heading) {
    IgdtPanelItem item = {
        static_cast<int16_t>(x), static_cast<int16_t>(y),
        static_cast<int16_t>(width), static_cast<int16_t>(height),
        fill, color, static_cast<uint8_t>(heading ? 1 : 3), std::vector<IgdtWchar>()
    };
    if (!text.isEmpty()) {
        const QByteArray utf8 = text.toUtf8();
        item.text.resize(241);
        const size_t count = IgdtUtf8ToUtf32(utf8.constData(), &item.text[0], item.text.size());
        for (size_t i = 0; i < count; ++i) {
            if (item.text[i] < 32) item.text[i] = ' ';
        }
        item.text.resize(count + 1);
        item.text[count] = 0;
    }
    m_panel.push_back(item);
}

void PhonePage::AddText(int x, int y, int width, int height, const QString& text, bool heading) {
    AddBox(x, y, width, height, 0, heading ? kForeground : kMuted, text, heading);
}

void PhonePage::AddButton(int x, int y, int width, const QString& text, Action action,
                          int argument, const QString& value, int parameter) {
    const bool focused = m_focus == static_cast<int>(m_buttons.size());
    const Button button = {x, y, width, 54, action, argument, parameter, value};
    m_buttons.push_back(button);
    AddBox(x, y, width, button.h, focused ? kFocus : kButton, kForeground, text, false);
}

void PhonePage::AddCommandButton(int x, int y, int width, const QString& text, uint8_t sub, int parameter) {
    AddButton(x, y, width, text, kBtCommand, sub, QString(), parameter);
}

void PhonePage::Refresh() {
    m_panel.clear();
    m_buttons.clear();
    if (m_overlay) AddBox(132, 122, 536, 256, kBackground, kForeground, QString(), false);
    else AddBox(0, 0, 800, 480, kBackground, kForeground, QString(), false);
    Build(VBTProxy::Instance()->GetState());
    if (!m_overlay && m_screen != kPhone) AddButton(556, 394, 204, "Back", kBack);
    IgdtUpdatePanel(m_screen, m_panel);
}

void PhonePage::RequestList(uint16_t first) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const bool contacts = m_screen == kContacts || m_screen == kContactsLoading;
    const unsigned total = contacts ? state.contacts_total : state.recent_total;
    const unsigned last = total ? std::min<unsigned>(first + 3, total - 1) : first + 3;
    BtCommand command = contacts ? BtContactsCommand(first, last, first < m_list_first ? 1 : 0) :
                                   BtHistoryCommand(4, first, last);
    if (bt->SendCommand(command)) {
        m_list_first = first;
        m_list_pending = true;
    }
}

void PhonePage::BuildList(const std::vector<BtContact>& list, const QString& empty) {
    if (m_list_pending) {
        AddText(28, 110, 700, 48, "Loading");
        return;
    }
    int y = 104;
    for (size_t i = 0; i < list.size() && y < 350; ++i) {
        const BtContact& contact = list[i];
        if (contact.numbers.empty() || contact.numbers.front().empty()) continue;
        const QString number = DeviceText(contact.numbers.front());
        QString label = DeviceText(contact.name);
        if (!label.isEmpty()) label += "  ";
        AddButton(40, y, 720, label + number, kCall, 0, number);
        y += 63;
    }
    if (y == 104) AddText(28, 110, 700, 48, empty);
    const BtState state = VBTProxy::Instance()->GetState();
    const unsigned total = m_screen == kContacts ? state.contacts_total : state.recent_total;
    if (m_list_first >= 4) AddButton(40, 394, 224, "Previous", kPageList, m_list_first - 4);
    if (m_list_first + 4U < total) AddButton(288, 394, 224, "Next", kPageList, m_list_first + 4);
}

void PhonePage::BuildDevices(const BtState& state) {
    int y = 104;
    for (size_t i = 0; i < state.paired.size(); ++i) {
        const BtDevice& device = state.paired[i];
        if ((device.services & kBtProfileHfp) == 0) continue;
        AddButton(40, y, 720, DeviceText(device.name), kConnect, device.id);
        y += 57;
    }
    if (y == 104) AddText(28, 110, 700, 48, "No paired phones");
}

void PhonePage::BuildCall(const BtState& state, bool overlay) {
    const BtCall* current = state.CurrentCall();
    if (!current) return;
    const BtCall& call = *current;
    const bool incoming = call.state == 5 || call.state == 6;
    const int top = overlay ? 148 : 94;
    AddText(overlay ? 150 : 28, top, 500, 48, incoming ? "Incoming call" : "Call in progress");
    const QString name = DeviceText(call.name.empty() ? call.number : call.name);
    AddText(overlay ? 150 : 28, top + 50, 500, 56, name, true);
    if (incoming) {
        AddButton(overlay ? 160 : 40, top + 122, 224, call.state == 6 ? "Hold and answer" : "Answer", kAnswer);
        AddButton(overlay ? 416 : 288, top + 122, 224, "Decline", kReject);
    } else {
        const QString duration = QString("%1:%2").arg(call.seconds / 60)
            .arg(call.seconds % 60, 2, 10, QLatin1Char('0'));
        AddText(overlay ? 150 : 28, top + 96, 450, 36, duration);
        AddButton(overlay ? 160 : 40, top + 141, 224, "End call", kHangUp);
        AddCommandButton(overlay ? 416 : 288, top + 141, 224, state.private_audio ?
                         "Use hands-free audio" : "Transfer to phone", 0x11, state.private_audio ? 0 : 1);
        if (!overlay && state.call_count > 1) AddCommandButton(536, top + 141, 224, "Swap", 0x29);
    }
}

int PhonePage::ButtonAt(int x, int y) const {
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const Button& b = m_buttons[i];
        if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void PhonePage::TouchScreenHandler(int32_t x, int32_t y, int32_t type) {
    if (!IsActive()) return;
    const int hit = ButtonAt(x, y);
    if (type == 3) m_press = hit;
    else if (type == 5) {
        const bool activate = hit >= 0 && hit == m_press;
        m_press = -1;
        if (activate) Activate(m_buttons[hit]);
    }
}

void PhonePage::AdvanceFocus(int step) {
    const int count = static_cast<int>(m_buttons.size());
    if (!IsActive() || !count) return;
    if (m_focus < 0 || m_focus >= count) m_focus = step > 0 ? 0 : count - 1;
    else m_focus = (m_focus + count + step) % count;
    Refresh();
}

void PhonePage::RREUpHandler() { AdvanceFocus(1); }
void PhonePage::RREDnHandler() { AdvanceFocus(-1); }

void PhonePage::RREPushHandler(int state) {
    if (IsActive() && (state == 4 || state == 6 || state == 8 || state == 10) && m_focus >= 0 &&
        m_focus < static_cast<int>(m_buttons.size())) Activate(m_buttons[m_focus]);
}

void PhonePage::ConnectProfile(uint16_t profile) {
    if (VBTProxy::Instance()->SendCommand(BtConnectCommand(m_selected, profile))) m_pending_profile = profile;
}

void PhonePage::Activate(const Button& button) {
    VDisplayProxy* display = VDisplayProxy::Instance();
    VBTProxy* bt = VBTProxy::Instance();
    switch (button.action) {
    case kBack:
        if (m_screen == kUnavailable) display->ForceClosePage(0x29);
        else if (m_screen == kUnableConnectA2dp) display->ForceClosePage(0x8e);
        else {
            if (m_screen == kVoiceDial) bt->SendCommand(BtMakeCommand(0x4d));
            display->RemovePage(m_screen);
        }
        break;
    case kOpen:
        if (button.argument == kSearch) bt->SetBtSourcePage(m_screen);
        display->PushPage(static_cast<uint8_t>(button.argument));
        break;
    case kDigit:
        if (m_digits.size() < kBtDialCapacity) m_digits += button.value;
        Refresh();
        break;
    case kErase:
        m_digits.chop(1);
        Refresh();
        break;
    case kPower:
        bt->SendCommand(BtPowerCommand(!bt->GetState().powered));
        break;
    case kSearchStart:
        if (bt->StartSearch()) {
            m_selected = BtDevice();
            m_pending_profile = 0;
            Refresh();
        }
        break;
    case kSearchCancel:
        bt->SendCommand(BtMakeCommand(4));
        break;
    case kCall: {
        if (!bt->GetState().Connected(kBtProfileHfp) || bt->GetCallNum()) break;
        const QByteArray number = button.value.toUtf8();
        if (bt->SendCommand(BtDialCommand(std::string(number.constData(), number.size())))) {
            display->RemovePage(m_screen);
        }
        break;
    }
    case kConnect:
        if (bt->RequestConnect(static_cast<uint8_t>(button.argument), kBtProfileHfp)) {
            m_selected.id = static_cast<uint8_t>(button.argument);
            m_pending_profile = kBtProfileHfp;
        }
        break;
    case kAnswer:
    case kReject: {
        const BtState state = bt->GetState();
        const BtCall* call = state.IncomingCall();
        if (call) bt->SendCommand(BtIncomingCallCommand(call->state, button.action == kAnswer));
        break;
    }
    case kHangUp:
        bt->SendCommand(BtMakeCommand(0x0c));
        break;
    case kPair: {
        const uint8_t index = static_cast<uint8_t>(button.argument);
        const BtState state = bt->GetState();
        for (size_t i = 0; i < state.discovered.size(); ++i) {
            if (state.discovered[i].id == index && bt->SendCommand(BtMakeCommand(6, &index, 1))) {
                m_selected = state.discovered[i];
                m_pending_profile = 0;
                break;
            }
        }
        break;
    }
    case kBtCommand: {
        const uint8_t sub = static_cast<uint8_t>(button.argument);
        const uint8_t payload = static_cast<uint8_t>(button.parameter);
        if (button.parameter >= 0) bt->SendCommand(BtMakeCommand(sub, &payload, 1));
        else bt->SendCommand(BtMakeCommand(sub));
        break;
    }
    case kConnectProfile:
        ConnectProfile(static_cast<uint16_t>(button.argument));
        break;
    case kPageList:
        RequestList(static_cast<uint16_t>(button.argument));
        Refresh();
        break;
    case kRename: {
        const QByteArray name = m_digits.toUtf8();
        if (name.isEmpty() || name.size() > 128) break;
        uint8_t payload[129];
        payload[0] = static_cast<uint8_t>(name.size());
        memcpy(payload + 1, name.constData(), payload[0]);
        if (bt->SendCommand(BtMakeCommand(0x3e, payload, payload[0] + 1))) display->RemovePage(m_screen);
        break;
    }
    case kConfirm:
        if (bt->ConfirmPair(button.argument != 0)) Refresh();
        break;
    case kPageAction:
        OnPageAction(button.argument);
        break;
    }
}

BluetoothNoticePage::BluetoothNoticePage(uint8_t screen, uint8_t slot, const char* heading,
                                         const char* detail, unsigned close_ticks)
    : PhonePage(screen, true), m_slot(slot), m_heading(heading), m_detail(detail),
      m_close_ticks(close_ticks) {}

void BluetoothNoticePage::Build(const BtState& state) {
    (void)state;
    AddText(150, 148, 500, 48, m_heading, true);
    AddText(150, 214, 500, 48, m_detail);
    AddButton(160, 290, 224, "Dismiss", kPageAction);
}

void BluetoothNoticePage::OnPageAction(int argument) {
    (void)argument;
    VDisplayProxy::Instance()->ForceClosePage(m_slot);
}

void BluetoothNoticePage::UpdateHeadlineDisplay() {
    if (m_close_ticks && --m_close_ticks == 0) VDisplayProxy::Instance()->ClosePage(m_slot);
}

} // namespace phone

namespace {

const struct PhonePageFactory {
    uint8_t screen;
    VBasePage* (*create)();
} kPages[] = {
    {phone::kPhone, &phone::CreateVPhoneMainPage},
    {phone::kDial, &phone::CreateVPhoneMainDialPage},
    {phone::kContacts, &phone::CreateVPhoneContactPage},
    {phone::kRecent, &phone::CreateVPhoneCallStackPage},
    {phone::kPhoneSetup, &phone::CreateVPhoneSetupPage},
    {phone::kBtSetup, &phone::CreateVPhoneSetupBluetoothSetupMainPage},
    {phone::kSearch, &phone::CreateVBtSearchResultPage},
    {phone::kPaired, &phone::CreateVPairedDevicesPage},
    {phone::kSelectPhone, &phone::CreateVPhoneSetupSelection},
    {phone::kIncoming, &phone::CreateVIncomingCallPop},
    {phone::kEmergency, &phone::CreatevPhoneCallExt},
    {phone::kUnavailable, &phone::CreateVPhoneNotInstalledPop},
    {phone::kHandover, &phone::CreateVPhoneActiveCallHandoverPop},
    {phone::kVoiceDial, &phone::CreateVPhoneVoiceDialPage},
    {phone::kRingtone, &phone::CreateVPhoneSetupInternalRingtonePage},
    {phone::kProfile, &phone::CreateVPhoneSetupProfilePage},
    {phone::kFavorites, &phone::CreateVEditFavoritePage},
    {phone::kDeleteProfile, &phone::CreateVProfileDelPage},
    {phone::kUnableConnectA2dp, &phone::CreateVConfirmBTUnableConnectA2dp},
    {phone::kBtSearchInProgress, &phone::CreateVBTSwdlErrorPop},
    {phone::kBtEnableAudio, &phone::CreateVBTEnableA2dpPop},
    {phone::kBtPairingInProgress, &phone::Createvconfirmbtswdlinprogress},
    {phone::kBtIgnitionRequired, &phone::CreateVInfoScontactErrGeneralPop},
    {phone::kUnableConnectProfile, &phone::CreateVConfirmProfileUnableConnectPop},
    {phone::kBtName, &phone::CreateVKeypadTextSpellerSetup},
    {phone::kProfileSelect, &phone::CreateVBtProfileSelectionPage},
    {phone::kContactsLoading, &phone::CreateVPhoneContactUpdatePage},
    {phone::kRecentLoading, &phone::CreateVPhoneCallStackUpdatePage},
};

} // namespace

bool IsPhonePage(uint8_t screen) {
    for (size_t i = 0; i < sizeof(kPages) / sizeof(kPages[0]); ++i) {
        if (kPages[i].screen == screen) return true;
    }
    return false;
}

VBasePage* CreatePhonePage(uint8_t screen) {
    for (size_t i = 0; i < sizeof(kPages) / sizeof(kPages[0]); ++i) {
        if (kPages[i].screen == screen) return kPages[i].create();
    }
    return 0;
}

unsigned PhonePageIgdtKeyHandler(const IgdtKeyEvent* ev) {
    if (!ev) return 0;
    const uint8_t key = ev->code >> 8;
    if (key < 6 || key > 8) {
        const int slot = phone::BluetoothNoticeSlot(ev->screen);
        if (slot < 0) return 0;
        VDisplayProxy* display = VDisplayProxy::Instance();
        if (MediaPopupKeyCloses(kPopupKeysCommon, key, ev->code & 0x0f,
                                VPowerProxy::Instance()->GetPlatformType())) {
            display->ForceClosePage(static_cast<uint8_t>(slot));
        }
        return display->ReleasePopupHardKey(key, *VPageManager::Instance());
    }
    if (VBasePage* page = VPageManager::Instance()->FindPage(ev->screen)) {
        if (key == 7) page->RREUpHandler();
        if (key == 8) page->RREDnHandler();
        if (key == 6) page->RREPushHandler(ev->code & 0x0f);
    }
    return hmi_wrapper_igdt_release_key(key) ? 1 : 0;
}
