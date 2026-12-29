// Stock source: display/page/popup/vdelpairingdevicepop.h
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VDELPAIRINGDEVICEPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VDELPAIRINGDEVICEPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
} // namespace STDPlusLogicalControlLibrary

class VDelPairingDevicePop : public VBasePage {
    Q_OBJECT
public:
    VDelPairingDevicePop();
    virtual ~VDelPairingDevicePop();

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

    virtual int GetScreenId() const { return 0xa7; }
    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

private slots:
    bool OnCancelClicked();
    bool OnDeleteClicked();

private:
    void InitDataToDynamicWare();

    int m_device_index;
    uint8_t m_device_addr[8];
    STDPlusLogicalControlLibrary::CompositeItem* m_backgroundline;
    STDPlusLogicalControlLibrary::CompositeItem* m_background;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnDelete;
    STDPlusLogicalControlLibrary::IgdtButton* m_btnCancel;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_lines[6];
};

#endif // RCD330_HMI_DISPLAY_PAGE_POPUP_VDELPAIRINGDEVICEPOP_H
