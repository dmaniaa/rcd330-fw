// Stock source: display/page/popup/valerta2dpnotenabledpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTA2DPNOTENABLEDPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTA2DPNOTENABLEDPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VAlertBTA2DPNotEnabledPop : public VBasePage {
    Q_OBJECT
public:
    VAlertBTA2DPNotEnabledPop();
    virtual ~VAlertBTA2DPNotEnabledPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x80; }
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

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTA2DPNOTENABLEDPOP_H
