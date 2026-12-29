// Stock source: display/page/popup/valertpairingdeletingfailedpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTPAIRINGDELETINGFAILEDPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTPAIRINGDELETINGFAILEDPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VAlertPairingDeletingFailedPop : public VBasePage {
    Q_OBJECT
public:
    VAlertPairingDeletingFailedPop();
    virtual ~VAlertPairingDeletingFailedPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x8b; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTPAIRINGDELETINGFAILEDPOP_H
