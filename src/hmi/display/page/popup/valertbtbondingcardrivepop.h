// Stock source: display/page/popup/valertbtbondingcardrivepop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTBTBONDINGCARDRIVEPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTBTBONDINGCARDRIVEPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VAlertBTBondingCarDrivePop : public VBasePage {
    Q_OBJECT
public:
    VAlertBTBondingCarDrivePop();
    virtual ~VAlertBTBondingCarDrivePop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x81; }
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int32_t type);

private slots:
    bool OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VALERTBTBONDINGCARDRIVEPOP_H
