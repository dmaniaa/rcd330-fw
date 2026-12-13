// Stock source: display/page/phone_setup/veditfavoritepage.cpp
#include "display/page/phone/phonepanel.h"

#include <algorithm>

#include "control_logic/subsystem/bt/vbtproxy.h"

namespace phone {
namespace {

const BtContact* FavoriteAt(const BtState& state, uint8_t slot) {
    for (size_t i = 0; i < state.favorites.size(); ++i) {
        if (state.favorites[i].index == slot) return &state.favorites[i];
    }
    return 0;
}

} // namespace

class VEditFavoritePage : public PhonePage {
public:
    VEditFavoritePage();
    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private:
    enum {
        kSelectAll = 5, kChooseContact, kDelete, kConfirmDelete, kCancelEdit,
        kPreviousContacts, kNextContacts, kFirstContact
    };

    virtual void Build(const BtState& state);
    virtual void OnPageAction(int action);
    void ResetEdit();
    void ShowContacts(const BtState& state);
    void RequestContacts(const BtState& state, uint16_t first);

    uint8_t m_owner_id;
    uint8_t m_slot;
    bool m_confirm_delete;
    bool m_choosing_contact;
    bool m_loading;
    uint16_t m_first_contact;
    BtContact m_selected;
    std::vector<BtContact> m_contacts;
};

// 0x001312a0 VEditFavoritePage::VEditFavoritePage
VEditFavoritePage::VEditFavoritePage() : PhonePage(kFavorites), m_owner_id(0) {
    ResetEdit();
}

void VEditFavoritePage::Start() {
    m_owner_id = 0;
    ResetEdit();
    PhonePage::Start();
}

void VEditFavoritePage::OnReceiveMsg(const DISPLAY_MSG& msg) {
    if (msg.type == kDisplayMsgBt && msg.sub == 0x20) m_loading = false;
    PhonePage::OnReceiveMsg(msg);
}

void VEditFavoritePage::ResetEdit() {
    m_slot = 0;
    m_confirm_delete = false;
    m_choosing_contact = false;
    m_loading = false;
    m_first_contact = 0;
    m_selected.index = 0;
}

void VEditFavoritePage::ShowContacts(const BtState& state) {
    m_contacts = state.contacts;
    if (m_loading) {
        AddText(28, 104, 720, 54, "Loading contacts");
    } else {
        int y = 104;
        for (size_t i = 0; i < m_contacts.size() && y <= 275; ++i) {
            const BtContact& contact = m_contacts[i];
            if (contact.numbers.empty() ||
                BtAddFavoriteCommand(m_slot, contact.name, contact.numbers.front()).empty()) continue;
            const QString label = DeviceText(contact.name);
            const QString number = DeviceText(contact.numbers.front());
            AddButton(40, y, 720, label.isEmpty() ? number : label + "  " + number,
                      kPageAction, kFirstContact + static_cast<int>(i));
            y += 57;
        }
        if (y == 104) AddText(28, 104, 720, 54, "No contacts available");
    }
    if (!m_loading && m_first_contact >= 4) AddButton(40, 394, 204, "Previous", kPageAction, kPreviousContacts);
    if (!m_loading && m_first_contact + 4U < state.contacts_total)
        AddButton(288, 394, 204, "Next", kPageAction, kNextContacts);
    AddButton(526, 334, 234, "Back to favorites", kPageAction, kCancelEdit);
}

void VEditFavoritePage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Favorites", true);
    const BtDevice* owner = state.Connected(kBtProfileHfp);
    const uint8_t owner_id = owner ? owner->id : 0;
    if (!owner_id || owner_id != m_owner_id) {
        ResetEdit();
        m_owner_id = owner_id;
    }
    if (!owner_id) {
        AddText(28, 104, 720, 54, "No phone connected");
        return;
    }
    if (m_choosing_contact) {
        ShowContacts(state);
        return;
    }
    if (m_slot) {
        if (m_confirm_delete) {
            AddText(28, 104, 720, 54, m_slot == kSelectAll ? "Delete all favorites?" : "Delete this favorite?");
            AddButton(40, 244, 224, "Delete", kPageAction, kConfirmDelete);
        } else {
            const BtContact* favorite = FavoriteAt(state, m_slot);
            AddText(28, 104, 720, 54, favorite ? DeviceText(favorite->name) : QString());
            AddButton(40, 174, 360, favorite ? "Replace from contacts" : "Add from contacts",
                      kPageAction, kChooseContact);
            if (favorite) AddButton(40, 244, 224, "Delete", kPageAction, kDelete);
        }
        AddButton(288, 244, 224, "Cancel", kPageAction, kCancelEdit);
        return;
    }
    for (uint8_t slot = 1; slot <= 4; ++slot) {
        const BtContact* favorite = FavoriteAt(state, slot);
        QString label = favorite ? DeviceText(favorite->name) : QString("Empty");
        if (favorite && label.isEmpty()) label = DeviceText(favorite->numbers.front());
        AddButton(40, 104 + (slot - 1) * 57, 720, QString("%1  %2").arg(slot).arg(label),
                  kPageAction, slot);
    }
    if (!state.favorites.empty()) AddButton(40, 394, 224, "Delete all", kPageAction, kSelectAll);
}

void VEditFavoritePage::RequestContacts(const BtState& state, uint16_t first) {
    const unsigned last = state.contacts_total ? std::min<unsigned>(first + 3, state.contacts_total - 1) : first + 3;
    m_loading = VBTProxy::Instance()->SendCommand(BtContactsCommand(first, last, first < m_first_contact ? 1 : 0));
    if (m_loading) m_first_contact = first;
}

void VEditFavoritePage::OnPageAction(int action) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    const BtDevice* owner = state.Connected(kBtProfileHfp);
    if (!owner || owner->id != m_owner_id) {
        Refresh();
        return;
    }
    const BtContact* favorite = FavoriteAt(state, m_slot);
    if (action >= kFirstContact) {
        const size_t index = action - kFirstContact;
        if (index < m_contacts.size() && index < state.contacts.size() &&
            m_contacts[index] == state.contacts[index] && !m_contacts[index].numbers.empty() &&
            (favorite ? *favorite == m_selected : m_selected.index == 0)) {
            if (bt->SendCommand(BtAddFavoriteCommand(m_slot, m_contacts[index].name,
                                                     m_contacts[index].numbers.front()))) ResetEdit();
        }
    } else if (action == kChooseContact) {
        m_choosing_contact = true;
        if (!state.contacts_received || (!state.contacts.empty() && state.contacts.front().index >= 4))
            RequestContacts(state, 0);
    } else if (action == kPreviousContacts) {
        RequestContacts(state, m_first_contact - 4);
    } else if (action == kNextContacts) {
        RequestContacts(state, m_first_contact + 4);
    } else if (action == kDelete || action == kSelectAll) {
        if (action == kSelectAll) m_slot = kSelectAll;
        m_confirm_delete = true;
    } else if (action == kConfirmDelete) {
        if (m_slot == kSelectAll && !state.favorites.empty()) bt->SendCommand(BtMakeCommand(0x39));
        else if (favorite && *favorite == m_selected) bt->SendCommand(BtMakeCommand(0x38, &m_slot, 1));
        ResetEdit();
    } else if (action == kCancelEdit) {
        ResetEdit();
    } else if (action >= 1 && action <= 4) {
        m_slot = static_cast<uint8_t>(action);
        if (const BtContact* selected = FavoriteAt(state, m_slot)) m_selected = *selected;
    }
    Refresh();
}

VBasePage* CreateVEditFavoritePage() { return new VEditFavoritePage(); }

} // namespace phone
