// Stock source: display/page/popup/vprogresswaitingpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSWAITINGPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSWAITINGPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;
namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VProgressWaitingPop : public VBasePage {
    Q_OBJECT
public:
    VProgressWaitingPop();
    virtual ~VProgressWaitingPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xd7; }
    virtual void Start();
    virtual void Stop();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    VLoadingCtrl* m_DImgWaiting;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSWAITINGPOP_H
