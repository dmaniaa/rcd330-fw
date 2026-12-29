// Stock source: display/page/popup/vbtbondingssppop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VBTBONDINGSSPPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VBTBONDINGSSPPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VBTBondingSSPPop : public VBasePage {
    Q_OBJECT
public:
    VBTBondingSSPPop();
    virtual ~VBTBondingSSPPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0x75; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnCancelClicked();
    bool OnConfirmClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnConfirm;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VBTBONDINGSSPPOP_H
