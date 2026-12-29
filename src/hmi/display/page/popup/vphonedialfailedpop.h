// Stock source: display/page/popup/vphonedialfailedpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEDIALFAILEDPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEDIALFAILEDPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VPhoneDialFailedPop : public VBasePage {
    Q_OBJECT
public:
    VPhoneDialFailedPop();
    virtual ~VPhoneDialFailedPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x90; }
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int raw_type);

private slots:
    bool OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPHONEDIALFAILEDPOP_H
