// Stock source: display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_1.h
#ifndef RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_ALERT_SYSTEM_SPELLER_DISCLAIMER_1_H
#define RCD330_HMI_DISPLAY_PAGE_SYSTEM_SETUP_VSYSTEMPOPUP_ALERT_SYSTEM_SPELLER_DISCLAIMER_1_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VSystemPopupAlertSystemSpellerDisclaimer1Page : public VBasePage {
    Q_OBJECT
public:
    VSystemPopupAlertSystemSpellerDisclaimer1Page();
    virtual ~VSystemPopupAlertSystemSpellerDisclaimer1Page();

    virtual void Start();
    virtual void Stop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;  // +0x68
    STDPlusLogicalControlLibrary::CompositeItem* m_background;      // +0x6c
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;              // +0x70
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];         // +0x74..+0x88
};

#endif
