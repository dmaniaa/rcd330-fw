// Stock source: display/page/popup/vsafecodeunlockassemblylinepopuppage.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VSAFECODEUNLOCKASSEMBLYLINEPOPUPPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VSAFECODEUNLOCKASSEMBLYLINEPOPUPPAGE_H

#include <stdint.h>

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtTextItem;
}

class VSafecodeUnlockAssemblyLinePopupPage : public VBasePage {
    Q_OBJECT
public:
    VSafecodeUnlockAssemblyLinePopupPage();
    virtual ~VSafecodeUnlockAssemblyLinePopupPage();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
    uint8_t m_unlock_count;
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VSAFECODEUNLOCKASSEMBLYLINEPOPUPPAGE_H
