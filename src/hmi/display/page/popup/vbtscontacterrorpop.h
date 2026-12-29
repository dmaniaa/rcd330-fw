// Stock source: display/page/popup/vbtscontacterrorpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VBTSCONTACTERRORPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VBTSCONTACTERRORPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VBTScontactErrorPop : public VBasePage {
    Q_OBJECT
public:
    VBTScontactErrorPop();
    virtual ~VBTScontactErrorPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x9e; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnOKClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnOK;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VBTSCONTACTERRORPOP_H
