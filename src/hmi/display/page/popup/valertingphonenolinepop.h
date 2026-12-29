// Stock source: display/page/popup/valertingphonenolinepop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTINGPHONENOLINEPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTINGPHONENOLINEPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VAlertPhoneNoLinePop : public VBasePage {
    Q_OBJECT
public:
    VAlertPhoneNoLinePop();
    virtual ~VAlertPhoneNoLinePop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x91; }
    virtual void Start();
    virtual void Stop();

private slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y);

private:
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnBack;
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTINGPHONENOLINEPOP_H
