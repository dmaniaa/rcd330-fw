// Stock source: display/page/etm/vetmhwmicrophone.cpp
//
// Screen 0x35: ETM Hardware Microphone level monitor (mV).
#ifndef RCD330_HMI_DISPLAY_PAGE_ETM_VETMHWMICROPHONE_H
#define RCD330_HMI_DISPLAY_PAGE_ETM_VETMHWMICROPHONE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class StaticList;
} // namespace STDPlusLogicalControlLibrary

class VETMHwMicrophonePage : public VBasePage {
    Q_OBJECT
public:
    VETMHwMicrophonePage();
    virtual ~VETMHwMicrophonePage();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

public slots:
    void OnBtnBackClicked();

private:
    void UpdateMicLevel();

    STDPlusLogicalControlLibrary::IgdtButton* m_btn_item1; // +0x68
    STDPlusLogicalControlLibrary::StaticList* m_list;      // +0x6c
};

#endif // RCD330_HMI_DISPLAY_PAGE_ETM_VETMHWMICROPHONE_H
