// Stock source: display/page/phone/vphonemaindialpage.cpp
#include "display/page/phone/phonepanel.h"

namespace phone {

class VPhoneMainDialPage : public PhonePage {
public:
    VPhoneMainDialPage();

private:
    virtual void Build(const BtState& state);
};

// 0x0008dc7c VPhoneMainDialPage::VPhoneMainDialPage
VPhoneMainDialPage::VPhoneMainDialPage() : PhonePage(kDial) {}

void VPhoneMainDialPage::Build(const BtState& state) {
    AddText(28, 22, 576, 54, m_digits.isEmpty() ? QString("Enter number") : m_digits, true);
    static const char digits[] = "123456789*0#";
    for (int i = 0; i < 12; ++i) {
        const QString label(QChar::fromLatin1(digits[i]));
        AddButton(40 + (i % 3) * 156, 100 + (i / 3) * 73, 140, label, kDigit, 0, label);
    }
    AddButton(556, 100, 204, "Delete digit", kErase);
    AddButton(556, 173, 204, "+", kDigit, 0, "+");
    if (state.Connected(kBtProfileHfp) && !m_digits.isEmpty()) {
        AddButton(556, 246, 204, "Call", kCall, 0, m_digits);
    }
}

VBasePage* CreateVPhoneMainDialPage() { return new VPhoneMainDialPage(); }

} // namespace phone
