// Stock source: display/page/phone_setup/vprofiledeletepage.cpp
#include "display/page/phone/phonepanel.h"

#include "control_logic/subsystem/bt/vbtproxy.h"

namespace phone {

class VProfileDelPage : public PhonePage {
public:
    VProfileDelPage();
    virtual void Start();

private:
    enum { kAll = -1, kCancel = -2, kConfirm = -3 };

    virtual void Build(const BtState& state);
    virtual void OnPageAction(int action);

    uint8_t m_owner_id;
    bool m_delete_all;
    BtUserProfile m_selected;
    std::vector<BtUserProfile> m_profiles;
};

// 0x0012c0c8 VProfileDelPage::VProfileDelPage
VProfileDelPage::VProfileDelPage() : PhonePage(kDeleteProfile), m_owner_id(0), m_delete_all(false), m_selected() {}

// 0x0012c030 VProfileDelPage::Start
void VProfileDelPage::Start() {
    m_owner_id = 0;
    PhonePage::Start();
}

// 0x0012b948 VProfileDelPage::UpdateListData
void VProfileDelPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Delete phone profiles", true);
    const BtDevice* owner = state.Connected(kBtProfileHfp);
    const uint8_t owner_id = owner ? owner->id : 0;
    if (!owner_id || owner_id != m_owner_id) {
        m_delete_all = false;
        m_selected.id = 0;
        m_owner_id = owner_id;
    }
    m_profiles = state.other_profiles;
    if (!owner_id || m_profiles.empty()) {
        m_delete_all = false;
        m_selected.id = 0;
        AddText(28, 104, 720, 54, owner_id ? "No other phone profiles" : "No phone connected");
        return;
    }
    if (m_delete_all || m_selected.id) {
        const QString label = DeviceText(m_selected.name);
        AddText(40, 104, 720, 54, m_delete_all ? QString("Delete all other phone profiles?") :
                (label.isEmpty() ? QString("Delete this phone profile?") : label));
        AddButton(40, 174, 224, "Delete", kPageAction, kConfirm);
        AddButton(288, 174, 224, "Cancel", kPageAction, kCancel);
        return;
    }
    for (size_t i = 0; i < m_profiles.size(); ++i) {
        const QString name = DeviceText(m_profiles[i].name);
        AddButton(40, 104 + 57 * i, 720, name.isEmpty() ? QString("Unnamed phone") : name,
                  kPageAction, static_cast<int>(i));
    }
    AddButton(40, 394, 280, "Delete all other profiles", kPageAction, kAll);
}

void VProfileDelPage::OnPageAction(int action) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const BtDevice* owner = state.Connected(kBtProfileHfp);
    if (!owner || owner->id != m_owner_id) {
        Refresh();
        return;
    }
    if (action == kConfirm) {
        if (m_delete_all && !state.other_profiles.empty()) {
            bt->SendCommand(BtMakeCommand(0x3b));
        } else {
            for (size_t i = 0; i < state.other_profiles.size(); ++i) {
                if (state.other_profiles[i] == m_selected) {
                    bt->SendCommand(BtDeleteProfileCommand(m_selected.id));
                    break;
                }
            }
        }
    }
    m_delete_all = action == kAll;
    m_selected.id = 0;
    if (action >= 0 && static_cast<size_t>(action) < m_profiles.size()) m_selected = m_profiles[action];
    Refresh();
}

VBasePage* CreateVProfileDelPage() { return new VProfileDelPage(); }

} // namespace phone
