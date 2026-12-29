// Stock source: display/page/popup/vinfocontactavailablepop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOCONTACTAVAILABLEPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOCONTACTAVAILABLEPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VInfoContactAvailablePop : public VBasePage {
    Q_OBJECT
public:
    VInfoContactAvailablePop();
    virtual ~VInfoContactAvailablePop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xc1; }
    virtual void Start();
    virtual void Stop();
    virtual void TouchScreenHandler(int32_t x, int32_t y, int raw_type);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOCONTACTAVAILABLEPOP_H
