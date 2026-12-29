// Stock source: display/page/popup/vprogresspersonalwaitpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSPERSONALWAITPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSPERSONALWAITPOP_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;
class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VProgressPersonalWaitPop : public VBasePage {
    Q_OBJECT
public:
    VProgressPersonalWaitPop();
    virtual ~VProgressPersonalWaitPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xd5; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    VLoadingCtrl* m_DImgWaiting;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSPERSONALWAITPOP_H
