// Stock source: display/page/phone/vphonemainpage.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEMAINPAGE_H
#define RCD330_HMI_DISPLAY_PAGE_PHONE_VPHONEMAINPAGE_H

#include <stdint.h>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

class VLoadingCtrl;

namespace STDPlusLogicalControlLibrary {
class IgdtButton;
class IgdtImageItem;
class IgdtTextItem;
class VCallInterActiveCtrl;
class VDynamicItem;
class VEditFavoriteButtonCtrl;
class VSelectButtonCtrl;
class VWidthVariableButton;
} // namespace STDPlusLogicalControlLibrary

class VPhoneMainPage : public VBasePage {
    Q_OBJECT
public:
    VPhoneMainPage();
    virtual ~VPhoneMainPage();

    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);

    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnMirrlinkClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnDialClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnPbClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnCallListClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnSmsClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnVoiceClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnSetupClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnUserBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnNoPhoneBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnFindPhoneBtnClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnPreset1Clicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnPreset2Clicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnPreset3Clicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnPreset4Clicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnPreset1LongPress(Item* item, int32_t x, int32_t y);
    void OnPreset2LongPress(Item* item, int32_t x, int32_t y);
    void OnPreset3LongPress(Item* item, int32_t x, int32_t y);
    void OnPreset4LongPress(Item* item, int32_t x, int32_t y);
    void OnCallHangupClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnCallMuteClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnCallPrivateClicked(Item* item, int32_t x, int32_t y, int32_t press_type);
    void OnCallHoldClicked(Item* item, int32_t x, int32_t y, int32_t press_type);

private:
    void InitDataToDynamicWare();
    void UpdateAppLinkButton();
    void UpdateUnavailableState();
    void UpdateLeftHeader();
    void UpdateNetworkStatus();
    void UpdateControlBar();
    void UpdateRightContainer();
    void UpdatePresetButtons();
    void UpdateCallOverlay();
    void DialFavorite(int slot);
    void EditFavorite(int slot);

    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_link;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_carplay;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_dial;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_pb;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_call_list;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_btn_sms;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_voice;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_setup;

    STDPlusLogicalControlLibrary::VWidthVariableButton* m_btn_tel_phone;
    STDPlusLogicalControlLibrary::VWidthVariableButton* m_btn_discon_phone;
    STDPlusLogicalControlLibrary::IgdtButton* m_btn_no_phone;

    STDPlusLogicalControlLibrary::VEditFavoriteButtonCtrl* m_presets[4];
    STDPlusLogicalControlLibrary::IgdtImageItem* m_img_roaming;
    STDPlusLogicalControlLibrary::IgdtImageItem* m_img_handset;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_txt_loading1;
    STDPlusLogicalControlLibrary::IgdtTextItem* m_txt_loading2;
    VLoadingCtrl* m_loading_conn;
    STDPlusLogicalControlLibrary::VDynamicItem* m_right_container;
    STDPlusLogicalControlLibrary::VDynamicItem* m_left_call_container;
    STDPlusLogicalControlLibrary::VDynamicItem* m_unavailable_branch;
    STDPlusLogicalControlLibrary::VCallInterActiveCtrl* m_right_call;
    STDPlusLogicalControlLibrary::VCallInterActiveCtrl* m_left_call;

    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_right_call_btns[6];
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_left_call_btns[6];
};

#endif
