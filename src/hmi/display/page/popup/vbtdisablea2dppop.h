// Stock source: display/page/popup/vbtdisablea2dppop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VBTDISABLEA2DPPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VBTDISABLEA2DPPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VBTDisableA2dpPop : public VBasePage {
    Q_OBJECT
public:
    VBTDisableA2dpPop();
    virtual ~VBTDisableA2dpPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xaa; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    bool OnCancelClicked();
    bool OnSwitchOffClicked();

private:
    void InitDataToDynamicWare();

    bool m_sent_disable;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnSwitchOff;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VBTDISABLEA2DPPOP_H
