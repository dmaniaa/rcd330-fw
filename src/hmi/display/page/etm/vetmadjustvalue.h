// Stock source: display/page/etm/vetmadjustvalue.cpp
//
// Screen 0x4b: ETM numeric timer / brightness adjuster.
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMADJUSTVALUE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMADJUSTVALUE_H

#include <stdint.h>

#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VETMAdjustValuerPage : public VBasePage {
    Q_OBJECT
public:
    VETMAdjustValuerPage();
    virtual ~VETMAdjustValuerPage();

    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackButton(Item*, int32_t, int32_t, int32_t);
    void OnMinusButton(Item*, int32_t, int32_t, int32_t);
    void OnAddButton(Item*, int32_t, int32_t, int32_t);
    void OnToneBtnClicked(Item*, int32_t, int32_t, int32_t);

private:
    void InitScreen();
    void UpdateScreen();
    void SetValue(bool inc);

    int32_t m_type;                                              // +0x68
    EtmAdjustSpec m_spec;                                        // +0x6c..+0x78
    uint8_t m_auto_brightness;                                   // +0x7c
    uint8_t m_got_brightness;                                    // +0x7d
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_add;         // +0x80
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_minus;       // +0x84
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_auto; // +0x88
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMADJUSTVALUE_H
