// Stock source: display/page/popup/vincomingcallpop.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_POPUP_VINCOMINGCALLPOP_H
#define RCD330_HMI_DISPLAY_PAGE_POPUP_VINCOMINGCALLPOP_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeItem;
class IgdtButton;
class IgdtTextItem;
class VDynamicItem;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VIncomingCallPop : public VBasePage {
    Q_OBJECT
public:
    VIncomingCallPop();
    virtual ~VIncomingCallPop();

    virtual void Start();
    virtual void Stop();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    bool OnCallClicked();
    bool OnMicMuteClicked();
    bool OnHangupClicked();

private:
    void InitDataToDynamicWare();
    void UpdatePopup();

    uint16_t m_has_incoming;
    uint16_t m_call_state;
    uint16_t m_mute_state;
    STDPlusLogicalControlLibrary::CompositeItem* m_content_bg;
    STDPlusLogicalControlLibrary::CompositeItem* m_content_divider;
    STDPlusLogicalControlLibrary::CompositeItem* m_content_divider2;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_name;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_text_incoming;
    STDPlusLogicalControlLibrary::VDynamicItem* m_incoming_icon;
    STDPlusLogicalControlLibrary::CompositeItem* m_button_divider1;
    STDPlusLogicalControlLibrary::CompositeItem* m_button_divider2;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_call;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_mic_mute;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_hangup;
};

#endif
