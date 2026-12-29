// Stock source: display/page/popup/valertbondingserviceerrorpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTBONDINGSERVICEERRORPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTBONDINGSERVICEERRORPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VAlertBondingServiceErrorPop : public VBasePage {
    Q_OBJECT
public:
    VAlertBondingServiceErrorPop();
    virtual ~VAlertBondingServiceErrorPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x86; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnOKClicked();
    bool OnHelpClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnHelp;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTBONDINGSERVICEERRORPOP_H
