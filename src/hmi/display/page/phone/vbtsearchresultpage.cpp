// Stock source: display/page/phone/vbtsearchresultpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VBtSearchResultPage : public PhonePage {
public:
    VBtSearchResultPage();

private:
    virtual void Build(const BtState& state);
    virtual void OnPageAction(int first);
    size_t m_first;
};

// 0x00096ddc VBtSearchResultPage::VBtSearchResultPage
VBtSearchResultPage::VBtSearchResultPage() : PhonePage(kSearch), m_first(0) {}

void VBtSearchResultPage::OnPageAction(int first) {
    m_first = static_cast<size_t>(first);
    Refresh();
}

void VBtSearchResultPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, "Find devices", true);
    if (state.passkey != UINT32_MAX) {
        AddText(28, 104, 720, 54, QString("Confirm code %1 on your device")
                .arg(state.passkey, 6, 10, QLatin1Char('0')));
        AddButton(40, 174, 320, "Pair", kConfirm, 1);
        AddButton(440, 174, 320, "Decline", kConfirm);
    } else {
        const QString status = state.pairing ? "Pairing" :
            (state.searching ? "Searching for devices" :
                (state.pairing_result == 0 ? "Device paired" :
                    (state.pairing_result == UINT32_MAX ? "" : "Pairing failed")));
        AddText(28, 90, 700, 40, status);
        if (m_first >= state.discovered.size()) m_first = 0;
        for (size_t i = 0; m_first + i < state.discovered.size() && i < 4; ++i) {
            const BtDevice& device = state.discovered[m_first + i];
            AddButton(40, 134 + static_cast<int>(i) * 62, 720,
                      DeviceText(device.name), kPair, device.id);
        }
        AddButton(40, 394, 246, state.searching ? "Stop search" : "Search",
                  state.searching ? kSearchCancel : kSearchStart);
        if (m_first >= 4) AddButton(298, 394, 118, "Previous", kPageAction, m_first - 4);
        if (m_first + 4 < state.discovered.size()) AddButton(428, 394, 118, "Next", kPageAction, m_first + 4);
    }
}

VBasePage* CreateVBtSearchResultPage() { return new VBtSearchResultPage(); }

} // namespace phone
