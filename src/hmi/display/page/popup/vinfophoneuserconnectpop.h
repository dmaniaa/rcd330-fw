// Stock source: display/page/popup/vinfophoneuserconnectpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOPHONEUSERCONNECTPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOPHONEUSERCONNECTPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VInfoPhoneUserConnectPop : public VBasePage {
    Q_OBJECT
public:
    VInfoPhoneUserConnectPop();
    virtual ~VInfoPhoneUserConnectPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xc5; }
    virtual void Start();
    virtual void Stop();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VINFOPHONEUSERCONNECTPOP_H
