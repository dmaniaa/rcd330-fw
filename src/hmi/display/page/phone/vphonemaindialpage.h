// Stock source: display/page/phone/vphonemaindialpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEMAINDIALPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEMAINDIALPAGE_H

#include <stdint.h>

#include <vector>

#include <QtCore/QString>

#include "control_logic/subsystem/bt/bt_state.h"
#include "display/controls/controlparts/listdatasource.h"
#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class DynamicList;
class IgdtButton;
class StaticList;
class VIgdtEditFieldCtrl;
class VKeyPadCtrl;
} // namespace STDPlusLogicalControlLibrary

class VPhoneMainDialPage : public VBasePage, public STDPlusLogicalControlLibrary::ListDataSource {
    Q_OBJECT
public:
    VPhoneMainDialPage();
    virtual ~VPhoneMainDialPage();

    virtual void Start();
    virtual void Stop();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual void KeyEvent(uint8_t key, uint8_t state);
    virtual void RREUpHandler();
    virtual void RREDnHandler();
    virtual void RREPushHandler(int state);

    virtual int32_t GetItemCount();
    virtual void BindDataToItem(int32_t index, STDPlusLogicalControlLibrary::Item* item);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnBtnBackClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnDialClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnBtnVoiceClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnMailboxClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnItemClicked(Item* item, int32_t index, int32_t press_type);
    void OnString(QString text);
    void OnKeyChar(uint32_t ch);

private:
    void RefreshMatches(const QString& digits);

    STDPlusLogicalControlLibrary::VIgdtEditFieldCtrl* m_edit;
    STDPlusLogicalControlLibrary::VKeyPadCtrl* m_keypad;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_dial;
    STDPlusLogicalControlLibrary::DynamicList* m_match_list;
    STDPlusLogicalControlLibrary::StaticList* m_mailbox_list;
    std::vector<BtContact> m_matches;
};

#endif
