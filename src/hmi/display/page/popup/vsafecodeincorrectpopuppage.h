// Stock source: display/page/popup/vsafecodeincorrectpopuppage.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VSAFECODEINCORRECTPOPUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VSAFECODEINCORRECTPOPUPPAGE_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
}

class VSafecodeIncorrectPopupPage : public VBasePage {
    Q_OBJECT
public:
    VSafecodeIncorrectPopupPage();
    virtual ~VSafecodeIncorrectPopupPage();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VSAFECODEINCORRECTPOPUPPAGE_H
