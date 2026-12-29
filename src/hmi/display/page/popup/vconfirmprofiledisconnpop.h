// Stock source: display/page/popup/vconfirmprofiledisconnpop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPROFILEDISCONNPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPROFILEDISCONNPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VConfirmProfileDisconnPop : public VBasePage {
    Q_OBJECT
public:
    VConfirmProfileDisconnPop();
    virtual ~VConfirmProfileDisconnPop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xbc; }
    virtual void Start();
    virtual void Stop();

private slots:
    bool OnCancelClicked();
    bool OnDisconnectClicked();

private:
    void InitDataToDynamicWare();

    uint8_t m_device_id;
    uint16_t m_profile_sel;
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnDisconnect;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VCONFIRMPROFILEDISCONNPOP_H
