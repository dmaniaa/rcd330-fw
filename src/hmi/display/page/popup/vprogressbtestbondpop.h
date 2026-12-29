// Stock source: display/page/popup/vprogressbtestbondpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSBTESTBONDPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSBTESTBONDPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;
namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VProgressBTEstBondPop : public VBasePage {
    Q_OBJECT
public:
    VProgressBTEstBondPop();
    virtual ~VProgressBTEstBondPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xd2; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnCancelClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    VLoadingCtrl* m_DImgWaiting;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VPROGRESSBTESTBONDPOP_H
