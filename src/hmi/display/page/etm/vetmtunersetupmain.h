// Stock source: display/page/etm/vetmtunersetupmain.cpp
//
// Screen 0x49: ETM AM/FM Setup menu (Frequency Adjustment / Tuner Special Setup).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSETUPMAIN_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSETUPMAIN_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
} // namespace STDPlusLogicalControlLibrary

class VETMTunerSetupMainPage : public VBasePage {
    Q_OBJECT
public:
    VETMTunerSetupMainPage();
    virtual ~VETMTunerSetupMainPage();

    virtual void Start();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBackButton(Item*, int32_t, int32_t, int32_t);
    void OnFrequencyButton(Item*, int32_t, int32_t, int32_t);
    void OnSpecialButton(Item*, int32_t, int32_t, int32_t);

private:
    void InitScreen();

    STDPlusLogicalControlLibrary::IgdtButton* m_frequency; // +0x68
    STDPlusLogicalControlLibrary::IgdtButton* m_special;   // +0x6c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMTUNERSETUPMAIN_H
