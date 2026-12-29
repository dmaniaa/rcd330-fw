// Stock source: display/page/popup/vcarconfirmpersonalsafetypop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCARCONFIRMPERSONALSAFETYPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCARCONFIRMPERSONALSAFETYPOP_H

#include "display/page/base/basepage.h"

struct IgdtKeyEvent;
class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmPersonalSafetyPop : public VBasePage {
    Q_OBJECT
public:
    VConfirmPersonalSafetyPop();
    virtual ~VConfirmPersonalSafetyPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xb6; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    void OnStopClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    VLoadingCtrl* m_DImgWaiting;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
    STDPlusLogicalControlLibrary::IgdtButton* m_btnStop;
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCARCONFIRMPERSONALSAFETYPOP_H
