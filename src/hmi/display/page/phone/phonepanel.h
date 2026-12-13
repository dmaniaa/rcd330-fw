#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_PHONEPANEL_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_PHONEPANEL_H

#include <QtCore/QString>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/igdt/igdt_scene.h"
#include "display/page/base/basepage.h"

namespace phone {

enum {
    kProfileSelect = 0x05, kDial = 0x06, kSearch = 0x07, kBtSetup = 0x5d, kRecent = 0x5e, kRecentLoading = 0x5f,
    kContacts = 0x60, kContactsLoading = 0x61, kPhone = 0x63, kFavorites = 0x64,
    kRingtone = 0x65, kPhoneSetup = 0x66, kPaired = 0x67, kDeleteProfile = 0x68, kProfile = 0x69,
    kSelectPhone = 0x6a, kVoiceDial = 0x6c, kEmergency = 0x7a, kBtIgnitionRequired = 0x8d,
    kBtSearchInProgress = 0x8e, kHandover = 0x8f, kUnavailable = 0x92, kBtEnableAudio = 0xac,
    kBtPairingInProgress = 0xaf, kUnableConnectA2dp = 0xb0, kIncoming = 0xb9,
    kUnableConnectProfile = 0xbd, kBtName = 0xf5
};

QString DeviceText(const std::string& value);

class PhonePage : public VBasePage {
public:
    explicit PhonePage(uint8_t screen, bool overlay = false);
    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);
    virtual void UpdateHeadlineDisplay() {}

protected:
    enum Action {
        kBack, kOpen, kPower, kSearchStart, kSearchCancel, kDigit, kErase,
        kCall, kConnect, kAnswer, kReject, kHangUp, kPair, kConfirm, kBtCommand, kRename, kPageList,
        kConnectProfile, kPageAction
    };
    void Refresh();
    virtual void Build(const BtState& state) = 0;
    virtual void OnPageAction(int argument) { (void)argument; }
    void BuildDevices(const BtState& state);
    void BuildList(const std::vector<BtContact>& contacts, const QString& empty);
    void BuildCall(const BtState& state, bool overlay);
    void AddText(int x, int y, int width, int height, const QString& text, bool heading = false);
    void AddButton(int x, int y, int width, const QString& text, Action action,
                   int argument = 0, const QString& value = QString(), int parameter = -1);
    void AddCommandButton(int x, int y, int width, const QString& text, uint8_t sub, int parameter = -1);
    void AddBox(int x, int y, int width, int height, uint32_t fill, uint32_t color,
                const QString& text, bool heading);
    QString m_digits;

private:
    struct Button {
        int x, y, w, h;
        Action action;
        int argument;
        int parameter;
        QString value;
    };
    int ButtonAt(int x, int y) const;
    void AdvanceFocus(int step);
    void Activate(const Button& button);
    void RequestList(uint16_t first);
    void ConnectProfile(uint16_t profile);

    const uint8_t m_screen;
    const bool m_overlay;
    IgdtPanel m_panel;
    std::vector<Button> m_buttons;
    uint16_t m_list_first;
    bool m_list_pending;
    BtDevice m_selected;
    uint16_t m_pending_profile;
    int m_focus;
    int m_press;
};

class BluetoothNoticePage : public PhonePage {
public:
    BluetoothNoticePage(uint8_t screen, uint8_t slot, const char* heading, const char* detail,
                        unsigned close_ticks = 0);
    virtual void UpdateHeadlineDisplay();

private:
    virtual void Build(const BtState& state);
    virtual void OnPageAction(int argument);

    uint8_t m_slot;
    const char* m_heading;
    const char* m_detail;
    unsigned m_close_ticks;
};

VBasePage* CreateVPhoneMainPage();
VBasePage* CreateVPhoneMainDialPage();
VBasePage* CreateVPhoneContactPage();
VBasePage* CreateVPhoneContactUpdatePage();
VBasePage* CreateVPhoneCallStackUpdatePage();
VBasePage* CreateVBtProfileSelectionPage();
VBasePage* CreateVPhoneCallStackPage();
VBasePage* CreateVPhoneSetupPage();
VBasePage* CreateVPhoneSetupBluetoothSetupMainPage();
VBasePage* CreateVBtSearchResultPage();
VBasePage* CreateVPairedDevicesPage();
VBasePage* CreateVPhoneSetupSelection();
VBasePage* CreateVIncomingCallPop();
VBasePage* CreatevPhoneCallExt();
VBasePage* CreateVPhoneNotInstalledPop();
VBasePage* CreateVPhoneActiveCallHandoverPop();
VBasePage* CreateVPhoneVoiceDialPage();
VBasePage* CreateVPhoneSetupInternalRingtonePage();
VBasePage* CreateVPhoneSetupProfilePage();
VBasePage* CreateVEditFavoritePage();
VBasePage* CreateVProfileDelPage();
VBasePage* CreateVConfirmBTUnableConnectA2dp();
VBasePage* CreateVBTSwdlErrorPop();
VBasePage* CreateVBTEnableA2dpPop();
VBasePage* Createvconfirmbtswdlinprogress();
VBasePage* CreateVInfoScontactErrGeneralPop();
VBasePage* CreateVConfirmProfileUnableConnectPop();
VBasePage* CreateVKeypadTextSpellerSetup();

} // namespace phone

#endif
