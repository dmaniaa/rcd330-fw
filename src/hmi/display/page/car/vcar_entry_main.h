// Stock source: display/page/car/vcar_entry_main.cpp
#ifndef RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_ENTRY_MAIN_H
#define RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_ENTRY_MAIN_H

#include <QtCore/QTimer>

#include "display/igdt/igdt_keyfocus.h"
#include "display/page/base/basepage.h"

namespace STDPlusLogicalControlLibrary {
class CompositeBackground;
class CompositeItem;
class IgdtButton;
class IgdtImageItem;
class ItemBase;
class VDropdownCtrl;
class VDynamicItem;
class VlpushupCtrl;
class VSelectButtonCtrl;
} // namespace STDPlusLogicalControlLibrary

class VLoadingCtrl;

class VCarEntryMain : public VBasePage {
    Q_OBJECT
public:
    VCarEntryMain();
    virtual ~VCarEntryMain();

    virtual int GetScreenId() const { return 0x0a; }
    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
    virtual void OnReceiveMsg(const DISPLAY_MSG& msg);
    virtual bool DispatchIgdtTouch(uint32_t tag, const IgdtTouchEvent& ev);

    // Stock 0x0025cb18 / 0x00262fb4: push-up active flag (+0x1448) and type (+0x208).
    bool getPushUpFlag() const { return m_pushup_flag; }
    int getPushUptype() const { return m_pushup_type; }

    // Thread-safe snapshots read by VControlTask on the control thread.
    static int PublishedPushUpFlag();
    static int PublishedPushUpType();

    // 0x00257fa4 hmi_car_entry_main_event_handler
    static unsigned IgdtKeyHandler(const IgdtKeyEvent* ev);

private slots:
    void OnConSetupClicked();
    void OnConVehicleClicked();
    void OnConSourceClicked();
    void OnCarMainPreClicked();
    void OnCarMainNextClicked();
    void OnPuDdClicked();
    void OnPuVsClicked();
    void OnVsSSTClicked();
    void OnTunerPreClicked();
    void OnTunerNextClicked();
    void OnMediaPreClicked();
    void OnMediaNextClicked();
    void OnMediaPlpaClicked();
    void OnRefreshScreen();

private:
    void init_screen();
    void updatekmeorclimatronic();
    void updatekmesetup();
    void updatekmestate();
    void SetBtnShow();
    void SetBtnTouchArea();
    void setVehicleType();
    bool ifShowConbarVehicle() const;
    void updateCarComputerDrivingData();
    void updateCarComputerValue(int trip_index);
    void updateCarComputerRange();
    void updateCarIconPos(unsigned range, uint8_t unit);
    void initilizePushUp();
    void hideMiniPlayer();
    void showTuneMiniPlayer();
    void showMediaMiniPlayer();
    void updateTunerMiniplayer();
    void updateMediaMiniplayer();
    void updateVsButtons();
    void updateSourceButton();
    void setEntryMainType(int idx);
    void publishPushUpState();

    STDPlusLogicalControlLibrary::IgdtButton* m_car_main_pre;
    STDPlusLogicalControlLibrary::IgdtButton* m_car_main_next;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_conbar_vehicle;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_conbar_source;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_conbar_pheater;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_conbar_wheater;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_conbar_sheater;
    STDPlusLogicalControlLibrary::IgdtButton* m_conbar_setup;
    STDPlusLogicalControlLibrary::IgdtImageItem* m_pArrow;
    STDPlusLogicalControlLibrary::VDynamicItem* m_entry_main_type;

    STDPlusLogicalControlLibrary::CompositeItem* m_mini_bgs[10];
    STDPlusLogicalControlLibrary::CompositeBackground* m_pu_bg;
    STDPlusLogicalControlLibrary::IgdtButton* m_pu_dd;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_pu_vs;
    STDPlusLogicalControlLibrary::VlpushupCtrl* m_view_pushup;

    STDPlusLogicalControlLibrary::IgdtButton* m_vs_warn;
    STDPlusLogicalControlLibrary::IgdtButton* m_vs_ss;
    STDPlusLogicalControlLibrary::IgdtButton* m_vs_ss_t;
    STDPlusLogicalControlLibrary::IgdtButton* m_vs_user;
    STDPlusLogicalControlLibrary::IgdtButton* m_dropdown_vsuser_btn;
    STDPlusLogicalControlLibrary::VDropdownCtrl* m_dropdown_vsuser;

    STDPlusLogicalControlLibrary::IgdtButton* m_tuner_pre;
    STDPlusLogicalControlLibrary::IgdtButton* m_tuner_next;
    STDPlusLogicalControlLibrary::IgdtButton* m_media_pre;
    STDPlusLogicalControlLibrary::IgdtButton* m_media_next;
    STDPlusLogicalControlLibrary::VSelectButtonCtrl* m_media_plpa;
    VLoadingCtrl* m_media_loading;

    QTimer m_refresh_timer;

    bool m_btn_show[6];          // +0x13ed..+0x13f2: vehicle, source, pheater, wheater, sheater, setup
    bool m_trip_avail[3];        // +0x13a8..+0x13aa (1=refuel, 0=start, 2=longterm)
    int m_trip_count;            // +0x13b0
    int m_trip;                  // +0x13b8: 0=start, 1=refuel, 2=longterm
    int m_entry_type;            // current branch on 0x100017b
    bool m_pushup_flag;          // +0x1448
    int m_pushup_type;           // +0x208: 0=none, 1=tuner, 2=media, 3=view
    bool m_keep_branch_on_hide;  // +0x1510
    uint8_t m_audio_mode;        // +0x201
    bool m_media_paused;         // +0x20d
};

#endif // RCD330_HMI_DISPLAY_PAGE_CAR_VCAR_ENTRY_MAIN_H
