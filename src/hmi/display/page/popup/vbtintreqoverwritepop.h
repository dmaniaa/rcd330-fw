// Stock source: display/page/popup/vbtintreqoverwritepop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VBTINTREQOVERWRITEPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VBTINTREQOVERWRITEPOP_H

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VBTIntReqOverwritePop : public VBasePage {
    Q_OBJECT
public:
    VBTIntReqOverwritePop();
    virtual ~VBTIntReqOverwritePop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xae; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    bool OnCancelClicked();
    bool OnConnectClicked();

private:
    void InitDataToDynamicWare();

    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnConnect;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VBTINTREQOVERWRITEPOP_H
