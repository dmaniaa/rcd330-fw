// Stock source: display/page/popup/vcarsetuppersonaloperationpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCARSETUPPERSONALOPERATIONPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCARSETUPPERSONALOPERATIONPOP_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class vCarSetupPersnalOperationPop : public VBasePage {
    Q_OBJECT
public:
    vCarSetupPersnalOperationPop();
    virtual ~vCarSetupPersnalOperationPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x74; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private:
    STDPlusLogicalControlLibrary::IgdtTextItem* m_firstTxt;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_secondTxt;
    STDPlusLogicalControlLibrary::CompositeItem* m_popBg;
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCARSETUPPERSONALOPERATIONPOP_H
