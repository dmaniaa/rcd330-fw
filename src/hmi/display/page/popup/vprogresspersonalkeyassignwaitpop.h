// Stock source: display/page/popup/vprogresspersonalkeyassignwaitpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSPERSONALKEYASSIGNWAITPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSPERSONALKEYASSIGNWAITPOP_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;
class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VProgressPersonalKeyAssignWaitPop : public VBasePage {
    Q_OBJECT
public:
    VProgressPersonalKeyAssignWaitPop();
    virtual ~VProgressPersonalKeyAssignWaitPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xd6; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    VLoadingCtrl* m_DImgWaiting;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSPERSONALKEYASSIGNWAITPOP_H
