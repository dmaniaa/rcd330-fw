// Stock source: display/page/keypad/vkeypad_textspellersetup.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VKeypad_TextSpellerSetupPage : public PhonePage {
public:
    VKeypad_TextSpellerSetupPage();

private:
    virtual void Build(const BtState& state);
};

// 0x001dca68 VKeypad_TextSpellerSetupPage::VKeypad_TextSpellerSetupPage
VKeypad_TextSpellerSetupPage::VKeypad_TextSpellerSetupPage() : PhonePage(kBtName) {}

void VKeypad_TextSpellerSetupPage::Build(const BtState& state) {
    AddText(28, 22, 700, 58, m_digits.isEmpty() ? DeviceText(state.friendly_name) : m_digits, true);
    static const char* const rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; rows[row][column]; ++column) {
            const QString label(QChar::fromLatin1(rows[row][column]));
            AddButton(24 + column * 76, 96 + row * 68, 70, label, kDigit, 0, label);
        }
    }
    AddButton(24 + 7 * 76, 300, 146, "Space", kDigit, 0, " ");
    AddButton(24 + 9 * 76, 300, 70, "Erase", kErase);
    if (!m_digits.trimmed().isEmpty()) AddButton(40, 394, 224, "Save name", kRename);
}

VBasePage* CreateVKeypadTextSpellerSetup() { return new VKeypad_TextSpellerSetupPage(); }

} // namespace phone
