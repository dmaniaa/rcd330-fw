// Stock source: display/page/base/pagemanager.cpp
#include "display/page/base/pagemanager.h"

#include <QtCore/QMutexLocker>

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "display/igdt/extend/igdt_wrapper.h"
#include "display/igdt/igdt_runtime.h"
#include "display/page/appconnect/vappconnectinfo.h"
#include "display/page/appconnect/vappnoconnection.h"
#include "display/page/base/basepage.h"
#include "display/page/tuner/vtunerautostore.h"
#include "display/page/tuner/vtunerdeletepreset.h"
#include "display/page/tuner/vtunermainpage.h"
#include "display/page/system_setup/vsystemsetupmainpage.h"
#include "display/page/system_setup/vsystemsetup_languageselectpage.h"
#include "display/page/system_setup/vsystemsetup_AddSpellerLanpage.h"
#include "display/page/system_setup/vsystemsetup_screensetuppage.h"
#include "display/page/system_setup/vsystemsetup_factorysetuppage.h"
#include "display/page/system_setup/vsystemsetup_systeminforpage.h"
#include "display/page/system_setup/vsystemsetup_unitspage.h"
#include "display/page/system_time_calendar/vsystemsetup_time_date_settings.h"
#include "display/page/system_time_calendar/vsystem_timeadjust.h"
#include "display/page/system_time_calendar/vsystem_dateadjust.h"
#include "display/page/system_setup/vsystemsetup_internalversioninforpage.h"
#include "display/page/system_setup/vsystemsetup_copyrightspage.h"
#include "display/page/service/vservice_data.h"
#include "display/page/service/vservice_fmam_monitors_main.h"
#include "display/page/service/vservice_mode_fmam_selectrelease_main.h"
#include "display/page/service/vservice_swdl_allshow.h"
#include "display/page/service/vservice_swdl_download_progress.h"
#include "display/page/service/vservice_swdl_main.h"
#include "display/page/service/vservice_swdl_reboot.h"
#include "display/page/diag/vdiag_displaytest.h"
#include "display/page/diag/vdiag_mqb_display_test.h"
#include "display/page/eol_test/veol_test.h"
#include "display/page/eol_test/veol_touch_panel_test.h"
#include "display/page/etm/vetmaudiofw.h"
#include "display/page/etm/vetmaudiomanage.h"
#include "display/page/etm/vetmaudiovolume.h"
#include "display/page/etm/vetmadjustvalue.h"
#include "display/page/etm/vetmdrivelevelspeller.h"
#include "display/page/etm/vetmhardwaremain.h"
#include "display/page/etm/vetmhmilookfeelpage.h"
#include "display/page/etm/vetmhmipicviewerpage.h"
#include "display/page/etm/vetmhwmicrophone.h"
#include "display/page/etm/vetmhwpartspage.h"
#include "display/page/etm/vetmmain.h"
#include "display/page/etm/vetmpowermanage.h"
#include "display/page/etm/vetmpowerspeller.h"
#include "display/page/etm/vetmradiomonitor.h"
#include "display/page/etm/vetmsoftware.h"
#include "display/page/etm/vetmsoundsetting.h"
#include "display/page/etm/vetmtouchscreentest.h"
#include "display/page/etm/vetmtunermonitor.h"
#include "display/page/etm/vetmtunersetupmain.h"
#include "display/page/etm/vetmtunerspecialsetup.h"
#include "display/page/etm/vetmtunerspeller.h"
#include "display/page/etm/vetmtunertimerinfo.h"
#include "display/page/etm/vetmversionhmi.h"
#include "display/page/etm/vetmversionmain.h"
#include "display/page/etm/vetmbtdeviceinfo.h"
#include "display/page/etm/vetmbtdevicespage.h"
#include "display/page/etm/vetmbterrorlogpage.h"
#include "display/page/etm/vetmcardiagmainpage.h"
#include "display/page/etm/vetmcarmucodepage.h"
#include "display/page/etm/vetmmediafileinfo.h"
#include "display/page/etm/vetmmediamonitor.h"
#include "display/page/etm/vetmswbtmainpage.h"
#include "display/page/etm/vetmswcarmainpage.h"
#include "display/page/etm/vetmswtelmainpage.h"
#include "display/page/etm/vetmandroidautomain.h"
#include "display/page/etm/vetmcarplay.h"
#include "display/page/etm/vetmdevicespreferencestatus.h"
#include "display/page/etm/vetmirrorlinkmain.h"
#include "display/page/car/vcar_climate.h"
#include "display/page/car/vcar_driveassistant.h"
#include "display/page/car/vcar_fsg_operate.h"
#include "display/page/car/vcar_entry_main.h"
#include "display/page/car/vcar_factorysetuppage.h"
#include "display/page/car/vcar_individual_profile_setup.h"
#include "display/page/car/vcarlightsetuppage.h"
#include "display/page/car/vcar_mfa.h"
#include "display/page/car/vcar_openclose.h"
#include "display/page/car/vcar_ops.h"
#include "display/page/car/vcarpdcsetup.h"
#include "display/page/car/vcarpersonaleditcopy.h"
#include "display/page/car/vcarpersonaleditmain.h"
#include "display/page/car/vcarpersonalmain.h"
#include "display/page/car/vcarpersonaltextspeller.h"
#include "display/page/car/vcar_seat_setting.h"
#include "display/page/car/vcar_service_interval.h"
#include "display/page/car/vcar_sight.h"
#include "display/page/car/vcar_tires.h"
#include "display/page/car/vcarsetuppage.h"
#include "display/page/car/vcarstartstop.h"
#include "display/page/climate/vclimate_pureair.h"
#include "display/page/climate/vClimate_main.h"
#include "display/page/climate/vClimate_setup.h"
#include "display/page/climate/vClimate_parkheater.h"
#include "display/page/climate/vClimate_timer_adjustment.h"
#include "display/page/climate/vClimate_timer_config.h"
#include "display/page/climate/vClimate_timer_range.h"
#include "display/page/climate/vClimate_seatheater_popup.h"
#include "display/page/sound/vsoundsetupmain.h"
#include "display/page/sound/vsoundvolumesetup.h"
#include "display/page/sound/vtonesetupfaderbalance.h"
#include "display/page/sound/vtonesetuptmb.h"
#include "display/page/sound/vsoundnormalvolumepopuppage.h"
#include "display/page/tuner/vtunersetup.h"
#include "display/page/tuner/vtunerstationlist.h"
#include "display/page/tuner/vtunerstationupdate.h"
#include "display/page/tuner/vtunerstorepreset.h"
#include "display/page/media/vmedia_main_overview.h"
#include "display/page/media/vmediabrwpage.h"
#include "display/page/media/vmedia_bt_setup_device_selection.h"
#include "display/page/media/vmedia_setup.h"
#include "display/page/keypad/vkeypad_textspellersetup.h"
#include "display/page/phone/vbtprofileselectionpage.h"
#include "display/page/phone/vbtsearchresultpage.h"
#include "display/page/phone/vphonecallstackpage.h"
#include "display/page/phone/vphonecallstackupdatepage.h"
#include "display/page/phone/vphonecontactpage.h"
#include "display/page/phone/vphonecontactupdatepage.h"
#include "display/page/phone/vphonemaindialpage.h"
#include "display/page/phone/vphonemainpage.h"
#include "display/page/phone/vphonesetupselection.h"
#include "display/page/phone/vphonevoicedialpage.h"
#include "display/page/phone_setup/veditfavoritepage.h"
#include "display/page/phone_setup/vpaireddevicespage.h"
#include "display/page/phone_setup/vphonesetupbluetoothsetupmainpage.h"
#include "display/page/phone_setup/vphonesetupinternalringtonepage.h"
#include "display/page/phone_setup/vphonesetuppage.h"
#include "display/page/phone_setup/vphonesetupprofilepage.h"
#include "display/page/phone_setup/vprofiledeletepage.h"
#include "display/page/popup/valerta2dpnotenabledpop.h"
#include "display/page/popup/valertbondinggeneralerrorpop.h"
#include "display/page/popup/valertbondingserviceerrorpop.h"
#include "display/page/popup/valertbtbondingcardrivepop.h"
#include "display/page/popup/valertbtconnectuserabortpop.h"
#include "display/page/popup/valertconngeneralerrpop.h"
#include "display/page/popup/valertdenyrolechangepop.h"
#include "display/page/popup/valertpairdelallfailedpop.h"
#include "display/page/popup/valertpairgeneralerrorpop.h"
#include "display/page/popup/valertpairingdeletingfailedpop.h"
#include "display/page/popup/valertpairpkerrpop.h"
#include "display/page/popup/valertpairtimeoutpop.h"
#include "display/page/popup/valertprofiledisconnpop.h"
#include "display/page/popup/valertingphonenolinepop.h"
#include "display/page/popup/vbtbondingssppop.h"
#include "display/page/popup/vbtbondingsuccesspop.h"
#include "display/page/popup/vbtbondinguserabort.h"
#include "display/page/popup/vbtconnuserabortpop.h"
#include "display/page/popup/vbtdisablea2dppop.h"
#include "display/page/popup/vbtdisableenginepop.h"
#include "display/page/popup/vbtenablea2dppop.h"
#include "display/page/popup/vbtenginenotdisabledpop.h"
#include "display/page/popup/vbtenginenotenabledpop.h"
#include "display/page/popup/vbtextreqpop.h"
#include "display/page/popup/vbthelppop.h"
#include "display/page/popup/vbtintreqoverwritepop.h"
#include "display/page/popup/vbtprofilenotavailablepop.h"
#include "display/page/popup/vbtscontacterrorpop.h"
#include "display/page/popup/vbtswdlerrorpop.h"
#include "display/page/popup/vconfirmbtswdlinprogress.h"
#include "display/page/popup/vconfirmbtunableconnecta2dp.h"
#include "display/page/popup/vconfirmcontactfailurepop.h"
#include "display/page/popup/vconfirmprofiledisconnpop.h"
#include "display/page/popup/vconfirmprofileunableconnectpop.h"
#include "display/page/popup/vdelallpairingdevicespop.h"
#include "display/page/popup/vdelpairingdevicepop.h"
#include "display/page/popup/vprogressbtbondingpkverifypop.h"
#include "display/page/popup/vprogressbtestbondpop.h"
#include "display/page/popup/vprogressbtestconnpop.h"
#include "display/page/popup/vprogressbtservreqpop.h"
#include "display/page/popup/vprogresspkreqpop.h"
#include "display/page/popup/vprogresssspenterpop.h"
#include "display/page/popup/vprogresswaitingpop.h"
#include "display/page/popup/vconfirmpersonalcommonpop.h"
#include "display/page/popup/vcar_fpa.h"
#include "display/page/popup/vcarconfirmpersonalsafetypop.h"
#include "display/page/popup/vcarfpasettingsreset.h"
#include "display/page/popup/vcarsetuppersonalkeyassign.h"
#include "display/page/popup/vcarsetuppersonaloperationpop.h"
#include "display/page/popup/vcartirecalcresult.h"
#include "display/page/popup/vcartiretpmsconfirm.h"
#include "display/page/popup/vclimatefunctionfailure.h"
#include "display/page/popup/vclimatesetupnotavailable.h"
#include "display/page/popup/vconfirmcarsetuppersonaloff.h"
#include "display/page/popup/vincomingcallpop.h"
#include "display/page/popup/vinfobatterywarningpop.h"
#include "display/page/popup/vinfocontactavailablepop.h"
#include "display/page/popup/vinfocontactincompletepop.h"
#include "display/page/popup/vinfofpaavailable.h"
#include "display/page/popup/vinfophoneuserconnectpop.h"
#include "display/page/popup/vinfoscontacterrgeneralpop.h"
#include "display/page/popup/vinfoservconnlostpop.h"
#include "display/page/popup/vphoneactivecallhandoverpop.h"
#include "display/page/popup/vphonecallextpop.h"
#include "display/page/popup/vphonedialfailedpop.h"
#include "display/page/popup/vphonefavoritedelallpop.h"
#include "display/page/popup/vphonefavoritedelpop.h"
#include "display/page/popup/vphonenotinstalledpop.h"
#include "display/page/popup/vphoneprofiledelallpop.h"
#include "display/page/popup/vphoneprofiledelpop.h"
#include "display/page/popup/vprogresspersonalkeyassignwaitpop.h"
#include "display/page/popup/vprogresspersonalwaitpop.h"
#include "display/page/popup/vsafecodeincorrectpopuppage.h"
#include "display/page/popup/vsafecodelockedpopuppage.h"
#include "display/page/popup/vsafecodeunlockassemblylinepopuppage.h"
#include "display/page/popup/vtempdonotforgetphonepop.h"
#include "display/page/popup/vvoicedialerror.h"
#include "display/page/popup/vvoicedialnotsupported.h"
#include "display/page/system_setup/vsystemsafecodeinputpage.h"
#include "display/page/media/vmedia_btactivecall_pop.h"
#include "display/page/media/vpopup_com.h"
#include "display/page/popup/vconfirmmediarcperrornofiles.h"
#include "display/page/popup/vconfirmmixrepeatsubfolder.h"
#include "display/page/system_setup/vsystemmedia_error_popuppage.h"
#include "display/page/system_setup/vsystemmedialoadingpopuppage.h"
#include "display/page/system_setup/vsystemmedianoaudiofilespopuppage.h"
#include "display/page/system_setup/vsystempopup_alert_system_battery_low_shutdownpage.h"
#include "display/page/system_setup/vsystempopup_confirm_system_battery_low_shutdown.h"
#include "display/page/system_setup/vsystempopup_alert_system_temperature_warning.h"
#include "display/page/system_setup/vsystempopup_alert_system_temperature_warning_display.h"
#include "display/page/system_setup/vsystempopup_confirm_system_temperature_warning_cd.h"
#include "display/page/system_setup/vsystempopup_alert_system_climate_error.h"
#include "display/page/system_setup/vsystempopup_alert_system_ops_errorpage.h"
#include "display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_1.h"
#include "display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_2.h"
#include "display/controls/controlbase/vcursorlogic.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "service/osal/osal_api.h"

namespace {

const char kFile[] = "display/page/base/pagemanager.cpp";
const uint8_t kNoScreen = 0xff;

// Screens ShowPage builds in phase 2 (kPhase2PageScreens lists them; the
// switch maps each to its page class).
const uint8_t kScrAppConnectInfo = 0x03;
const uint8_t kScrAppNoConnection = 0x04;
const uint8_t kScrClimatePopup = 0x1f;   // popup closed when a main page shows
const uint8_t kScrUnsupportedPopup = 0x26;
const uint8_t kScrKeepOnForce = 0x6c;    // RemovePagesAbove leaves it
const uint8_t kScrTunerAutoStore = 0xdd;
const uint8_t kScrTunerDeletePreset = 0xf8;
const uint8_t kScrTuner = 0xf9;
const uint8_t kScrTunerSetup = 0xfa;
const uint8_t kScrStationList = 0xfb;
const uint8_t kScrStationUpdate = 0xfc;
const uint8_t kScrTunerStorePreset = 0xfd;
const uint8_t kScrMediaMain = 0x52;
const uint8_t kScrMediaBrowse = 0x4f;
const uint8_t kScrMediaSetup = 0x53;
const uint8_t kScrMediaBtSelection = 0x50;
// The media popup screens (layer 18).
const uint8_t kScrPopupCom = 0x00;
const uint8_t kScrMediaError = 0x51;
const uint8_t kScrMediaErrorNoFiles = 0x77;
const uint8_t kScrBtActiveCall = 0x7f;
const uint8_t kScrMixRepeatSubfolder = 0xb5;
const uint8_t kScrCdDeviceError = 0xc8;
const uint8_t kScrMediaLoading = 0xc9;
const uint8_t kScrNoAudioFiles = 0xca;
const uint8_t kScrSdDeviceError = 0xcb;
const uint8_t kScrUsbDeviceError = 0xcc;

VPageManager* g_pageManager = 0;    // 0x009704e0
bool g_phase3Logged[256];           // ours: ShowPage log-once per missing page

// Case 0x52 of ShowPage (0x0002c34c): may the existing media page (built
// for page_channel) stay for the actual audio channel? has_screen_b9: page
// 0xb9 exists (checked while the audio mode is 0x0e / 0x11). Name is ours.
bool MediaMainPageReusable(int page_channel, int actual, bool has_screen_b9) {
    const uint8_t mode = VAudioProxy::Instance()->GetAudioMode();
    if ((mode == 0x0e || mode == 0x11) && has_screen_b9) return actual == page_channel;
    switch (actual) {
    case 3:
    case 5:
    case 6:
    case 7:
        if (VPowerProxy::Instance()->GetPowerState() == 7) return actual == page_channel;
        return actual == page_channel && VMediaProxy::Instance()->GetState().play_started != 0;
    case 4:
    case 0x10:
        return actual == page_channel;
    case 8:
        return page_channel == actual && VBTProxy::Instance()->GetState().player_ready;
    default:
        return true;
    }
}

} // namespace

// 0x0002b2a4 VPageManager::VPageManager
VPageManager::VPageManager()
    : QObject(0),
      m_top(0),
      m_inserting(0),
      m_force_show(false),
      m_popup_message(0),
      m_deferred_delete(0),
      m_mutex(QMutex::Recursive) {
    for (int i = 0; i < kLayerCount; ++i) {
        m_layers[i].page = 0;
        m_layers[i].scr_id = kNoScreen;
        m_layers[i].active = false;
    }
    m_saved.page = 0;
    m_saved.scr_id = kNoScreen;
    m_saved.active = false;
    // DEVIATION: stock's IGDT key handler table is static (0xdd -> 0x001b0434
    // at 0x004534b8, 0xf8 -> 0x00179b1c at 0x004535fc, 0xf9 -> 0x00121884 at
    // 0x00453608, 0xfa -> 0x001743cc at 0x00453614, 0xfb -> 0x0016b56c at
    // 0x00453620, 0xfc -> 0x0017375c at 0x0045362c, 0xfd -> 0x00178404 at
    // 0x00453638); ours registers them with the page manager.
    hmi_wrapper_igdt_set_screen_key_handler(0x05, VBtProfileSelectionPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x08, VCarClimatePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x0a, VCarEntryMain::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x0e, VCarMfaPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x10, VCarPdcSetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x16, VCarServiceIntervalPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x17, VCarSetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x19, VCarStartStop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x1a, VCarOpsPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x1f, VClimateMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x21, VClimateParkheaterPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x22, VClimateTimerAdjustmentPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x23, VClimateTimerConfigPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa5, VClimateSeatheaterPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x06, VPhoneMainDialPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x07, VBtSearchResultPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x5d, VPhoneSetupBluetoothSetupMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x5e, VPhoneCallStackPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x5f, VPhoneCallStackUpdatePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x60, VPhoneContactPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x61, VPhoneContactUpdatePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x63, VPhoneMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x64, VEditFavoritePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x65, VPhoneSetupInternalRingTonePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x66, VPhoneSetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x67, VPairedDevicesPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x68, VProfileDelPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x69, VPhoneSetupProfilePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x6a, VPhoneSetupSelection::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x6c, VPhoneVoiceDialPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x7a, vPhoneCallExt::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x8d, VInfoScontactErrGeneralPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x8e, VBTSwdlErrorPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x8f, VPhoneActiveCallHandoverPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x92, VPhoneNotInstalledPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xac, VBTEnableA2dpPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xaf, vconfirmbtswdlinprogress::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xb0, VConfirmBTUnableConnectA2dp::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xb9, VIncomingCallPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xbd, VConfirmProfileUnableConnectPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xf5, VKeypad_TextSpellerSetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrTunerAutoStore, VTunerAutoStorePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrTunerDeletePreset, VTunerDeletePresetPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrTuner, VTunerMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xee, VSystemSetupMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xed, VSystemSetupLanguageSelectPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe9, VSystemSetupAddSpellerLanPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xef, VSystemSetupScreensetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xeb, VSystemSetup_FactorySetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xf0, VSystemSetupSystemInforPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xf1, VSystemSetup_UnitsPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xf2, VSystem_Time_Date_SettingsPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xf3, VSystem_TimeAdjustPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe7, VSystem_DateAdjustPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xec, VSysteminternalVersionInforPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xea, VSystemCopyrightsPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe6, VSoundSetupMain::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xfe, VSoundVolumeSetup::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xf6, VToneSetupFaderBalance::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xf7, VToneSetupTMB::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xde, VSoundNormalVolumePopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrTunerSetup, VTunerSetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrStationList, VTunerStationListPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrStationUpdate, VTunerStationUpdatePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrTunerStorePreset, VTunerStorePresetPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMediaMain, VMediaMainOverview::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMediaBrowse, VMediaBrwPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMediaSetup, VMediaSetup::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMediaBtSelection, VMediaBtSetupDeviceSelection::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrPopupCom, vpopup_com::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMediaError, VSystemMediaErrorPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMediaErrorNoFiles, VConfirmMediaErrorNoFiles::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrBtActiveCall, vmedia_btactivecall_pop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMixRepeatSubfolder, VComfirmMixRepeatSubfolder::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrCdDeviceError, VSystemMediaCDDeviceErrorPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrMediaLoading, VSystemMediaLoadingPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrNoAudioFiles, VSystemMediaNoAudioFilesPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrSdDeviceError, VSystemMediaSDDeviceErrorPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(kScrUsbDeviceError, VSystemMediaUSBDeviceErrorPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x7e, VSystemPopupAlertSystemTemperatureWarningDisplayPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x93, VSystemPopupAlertSystemBatteryLowShutdownPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x94, VSystemPopupAlertSystemClimateErrorPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x95, VSystemPopupAlertsystemOpsErrorPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x96, VSystemPopupAlertSystemSpellerDisclaimer1Page::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x97, VSystemPopupAlertSystemSpellerDisclaimer2Page::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x98, VSystemPopupAlertSystemTemperatureWarningPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xbe, VSystemPopupConfirmSystemBatteryLowShutdownPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xbf, VSystemPopupConfirmSystemTemperatureWarningCDPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd9, VSafecodeIncorrectPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xda, VSafecodeLockedPopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xdb, VSafecodeUnlockAssemblyLinePopupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe8, VSystemSafecodeInputPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x74, vCarSetupPersnalOperationPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x9f, VCarFpaPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa0, VCarTireCalcResultPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa2, VCarTireTpmsConfirmPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa4, vClimateFunctionfailure::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa6, vClimateSetUpNotAvailable::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xb4, VConfirmFpaSettingsResetPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xb6, VConfirmPersonalSafetyPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc4, vInfoFpaAvailable::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd5, VProgressPersonalWaitPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd6, VProgressPersonalKeyAssignWaitPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x75, VBTBondingSSPPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x76, VBTExtReqPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x79, VBTBondingSuccessPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa7, VDelPairingDevicePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa8, VDelAllPairingDevicePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xa9, VConContactFailurePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xaa, VBTDisableA2dpPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xab, VBTDisableEnginePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xad, VBTHelpPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xae, VBTIntReqOverwritePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xbc, VConfirmProfileDisconnPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xcf, VProgressPKReqPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd0, VBTBondingPkVerifyPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd1, VProgressSSPEnterPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd2, VProgressBTEstBondPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd3, VProgressBTEstConnPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x80, VAlertBTA2DPNotEnabledPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x81, VAlertBTBondingCarDrivePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x82, VAlertGeneralErrorPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x83, VAlertPairGeneralErrorPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x84, VAlertPairPKErrPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x85, VAlertPairTimeoutPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x86, VAlertBondingServiceErrorPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x87, VAlertConnGeneralErrPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x88, VAlertBTConnectUserAbortPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x89, VAlertDenyRoleChangePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x8a, VAlertProfileDelAllFailedPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x8b, VAlertPairingDeletingFailedPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x8c, VAlertProfileDisconnPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x99, VBTBondingUserAbortPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x9a, VBTConnUserAbortPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x9b, VBTEngineNotDisabledPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x9c, VBTEngineNotEnabledPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x9d, VBTProfileNotAvailablePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x9e, VBTScontactErrorPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x90, VPhoneDialFailedPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x91, VAlertPhoneNoLinePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xb7, VPhoneFavoriteDelPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xb8, VPhoneFavoriteDelAllPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xba, VPhoneProfileDelPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xbb, VPhoneProfileDelAllPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc0, VInfoBatteryWarnPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc1, VInfoContactAvailablePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc2, VInfoContactIncompletePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc3, VInfoServConnLostPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc5, VInfoPhoneUserConnectPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc6, VVoicedialerror::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xc7, vvoicedialnotsupported::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xdc, VTempDoNotForgetPhonePop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd4, VProgressBTServReqPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xd7, VProgressWaitingPop::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe0, VService_FMAMMonitorsMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe1, VService_ModeFMAMSelectreleaseMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe2, VService_SWDLAllShowPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe3, VService_SWDLDownloadProgressPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe4, VService_SWDLMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0xe5, VService_SWDLRebootPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x25, vdiag_displaytest::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x59, vdiag_mqb_displaytest::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x27, VEol_TestPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x28, VEolTouchPanelTestPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x39, VETMMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x4e, VETMVersionMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x4d, VETMVersionHMIPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x3e, VETMSoftwarePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x2a, VETMAudioFwPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x2b, VETMAudioManagePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x2c, VETMAudioVolumePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x3f, VETMSoundSettingPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x3d, VETMRadioMonitorPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x47, VETMTunerMonitorPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x48, VETMTunerSpellerPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x49, VETMTunerSetupMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x4a, VETMTunerSpecialSetupPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x4b, VETMAdjustValuerPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x4c, VETMTunerTimerInfoPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x34, VETMHardwareMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x35, VETMHwMicrophonePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x36, VETMHardwarePartsPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x37, VETMHmiLookFeelPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x38, VETMHmiPicViewPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x42, VETMDriveLevelSpellerPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x43, VETMPowerManagerPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x44, VETMPowerSpellerPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x46, VETMTouchScreenTestPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x2d, VETMBtDeviceInfoPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x2e, VETMBtDevicesPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x2f, VETMBtErrorLogPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x30, VETMCarDiagMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x31, VETMCarMuCodePage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x3a, VETMMediaFileInfoPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x3b, VETMMediaMonitorPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x40, VETMSwBtMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x41, VETMSwCarMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x45, VETMSwTelMainPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x29, VETMAndroidAutoMain::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x32, VETMCarPlay::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x33, VETMDevicesPreferenceStatusPage::IgdtKeyHandler);
    hmi_wrapper_igdt_set_screen_key_handler(0x3c, VETMMirrorLink_Main::IgdtKeyHandler);
    // TODO(phase3x): stock has a key handler for almost every screen; each
    // page's plan registers its own. Already-ported screens without theirs:
    // 0x03 AppConnectInfo (0x00345a58) and 0x04 AppNoConn (0x0033a58c);
    // also 0xfe (0x001b6ad8) with the knob-count page of VKnobDriver.
}

VPageManager::~VPageManager() {}

// 0x0002b398 VPageManager::Instance
VPageManager* VPageManager::Instance() {
    if (!g_pageManager) {
        g_pageManager = new VPageManager();
    }
    return g_pageManager;
}

// Index of the first active entry showing scr_id, else -1. Name is ours
// (the lookup loop of 0x0002b8b8 / 0x0002b428 / 0x0002b4ac).
int VPageManager::FindEntry(uint8_t scr_id) const {
    for (int i = 0; i < kLayerCount; ++i) {
        if (m_layers[i].active && m_layers[i].scr_id == scr_id) return i;
    }
    return -1;
}

// 0x0002b8b8 VPageManager::FindPage
VBasePage* VPageManager::FindPage(uint8_t scr_id) const {
    QMutexLocker lock(&m_mutex);
    const int i = FindEntry(scr_id);
    return i < 0 ? 0 : m_layers[i].page;
}

// 0x0002bd88 VPageManager::GetLayerScreen
// Name is ours.
uint8_t VPageManager::GetLayerScreen(uint32_t layer) const {
    if (layer >= kLayerCount) return 0xff;
    const volatile Entry& e = m_layers[layer];
    return e.active ? e.scr_id : 0xff;
}

// IPageQuery: FindPage (0x0002b8b8) != NULL.
bool VPageManager::IsScreenShown(uint8_t scr_id) const {
    return FindPage(scr_id) != 0;
}

// 0x0002bb60 VPageManager::GetCurrentScreen
int VPageManager::GetCurrentScreen() const {
    QMutexLocker lock(&m_mutex);
    return m_layers[m_top].scr_id;
}

// 0x0002bb70 VPageManager::GetBaseScreen
int VPageManager::GetBaseScreen() const {
    QMutexLocker lock(&m_mutex);
    return m_layers[0].scr_id;
}

// Name is ours.
// 0x0002bd1c VPageManager::IsPopupAboveTop
bool VPageManager::IsPopupAboveTop() const {
    QMutexLocker lock(&m_mutex);
    for (int layer = m_top + 1; layer < kLayerCount; ++layer) {
        if (m_layers[layer].active) return VDisplayProxy::Instance()->IsPopupScreen(m_layers[layer].scr_id);
    }
    return false;
}

// Name is ours.
// 0x0002bb78 VPageManager::HasScreenEntry
bool VPageManager::HasScreenEntry(uint8_t scr_id) const {
    QMutexLocker lock(&m_mutex);
    for (int layer = 0; layer < kLayerCount; ++layer) {
        if (m_layers[layer].scr_id == scr_id) return true;
    }
    return false;
}

// 0x0002be30 VPageManager::IsScreenCovered
// Name is ours.
bool VPageManager::IsScreenCovered(uint8_t scr_id) const {
    QMutexLocker lock(&m_mutex);
    const VDisplayProxy* display = VDisplayProxy::Instance();
    for (int layer = IgdtScreenLayer(g_igdtTablesVw, scr_id) + 1; layer <= m_top && layer < kLayerCount; ++layer) {
        if (m_layers[layer].active && !display->IsPopupScreen(m_layers[layer].scr_id)) return true;
    }
    return false;
}

// 0x0002bbf8 VPageManager::IsScreenInStack
bool VPageManager::IsScreenInStack(uint8_t scr_id) const {
    QMutexLocker lock(&m_mutex);
    const VDisplayProxy* display = VDisplayProxy::Instance();
    if (!display->IsPopupScreen(m_layers[m_top].scr_id)) return false;
    if (m_top == 0) return false;
    int i = 0;
    while (i < m_top && !(m_layers[i].scr_id == scr_id && m_layers[i].active)) ++i;
    if (i == m_top) return false;
    int j = i + 1;
    while (j < m_top && !(m_layers[j].active && !display->IsPopupScreen(m_layers[j].scr_id))) ++j;
    return j == m_top;
}

// 0x0002c34c VPageManager::ShowPage
void VPageManager::ShowPage(uint8_t scr_id) {
    log_simple("INFO", " ==== HMI ==== INFO: ##########################VPageManager::ShowPage %d", scr_id);
    printlog(3, "INFO", kFile, "OnShowPage", 0x89,
             " ==== HMI ==== INFO: ##########################VPageManager::ShowPage %d", scr_id);
    VDisplayProxy* display = VDisplayProxy::Instance();
    // 0x0002beb4: a non-popup page closes the climate popup.
    if (display->GetPopPageState(kScrClimatePopup) == 1 && scr_id != 0 && !display->IsPopupScreen(scr_id)) {
        display->ForceClosePage(kScrClimatePopup);
    }

    QMutexLocker lock(&m_mutex);
    if (!ScreenHasPhase2Page(scr_id)) {
        // TODO(phase3): the other ~120 pages of the stock switch.
        if (!g_phase3Logged[scr_id]) {
            g_phase3Logged[scr_id] = true;
            log_simple("INFO", " ==== HMI ==== INFO: Phase-3 page %d not yet implemented", scr_id);
        }
        return;
    }
    VBasePage* page = 0;
    bool reuse = false;
    if (scr_id == kScrMediaMain) {
        // Case 0x52 of the stock switch: keep the media page while it shows
        // the actual channel, else close it and build a new one.
        VMediaMainOverview* existing_media = dynamic_cast<VMediaMainOverview*>(FindPage(scr_id));
        if (existing_media) {
            const int actual = VAudioProxy::Instance()->GetActualAudioChannel();
            log_simple("INFO", " ==== HMI ==== INFO: [Page Manager] pagechannage = %d, acturalchannal = %d",
                       existing_media->GetAudioChannel(), actual);
            if (MediaMainPageReusable(existing_media->GetAudioChannel(), actual, FindPage(0xb9) != 0)) {
                reuse = true;
            } else {
                ClosePage(scr_id);
            }
        }
    }
    switch (scr_id) {
    case kScrMediaMain:
        if (!reuse) page = new VMediaMainOverview();
        break;
    case kScrMediaBrowse:
        // Case 0x4f of the stock switch: an existing browse page stays as
        // it is (the knob on the media page asks to show it again).
        if (FindPage(scr_id)) return;
        page = new VMediaBrwPage();
        break;
    case kScrMediaSetup:
        page = new VMediaSetup();
        break;
    case kScrMediaBtSelection:
        page = new VMediaBtSetupDeviceSelection();
        break;
    case kScrAppConnectInfo:
        page = new vAppConnectInfo();
        break;
    case kScrAppNoConnection:
        // STOCK-QUIRK: any entry with screen 4, active or not, is reused.
        for (int i = 0; i < kLayerCount; ++i) {
            if (m_layers[i].scr_id == kScrAppNoConnection) reuse = true;
        }
        if (!reuse) page = new vAppNoConnection();
        break;
    case kScrTunerAutoStore:
        page = new VTunerAutoStorePage();
        break;
    case kScrTunerDeletePreset:
        page = new VTunerDeletePresetPage();
        break;
    case kScrTuner:
        page = new VTunerMainPage();
        break;
    case 0x08:
        page = new VCarClimatePage();
        break;
    case 0x0a:
        page = new VCarEntryMain();
        break;
    case 0x0e:
        page = new VCarMfaPage();
        break;
    case 0x16:
        page = new VCarServiceIntervalPage();
        break;
    case 0x17:
        page = new VCarSetupPage();
        break;
    case 0x19:
        page = new VCarStartStop();
        break;
    case 0x1e:
        page = new VClimatePureairPage();
        break;
    case 0x1f:
        page = new VClimateMainPage();
        break;
    case 0x20:
        page = new VClimateSetupPage();
        break;
    case 0x21:
        page = new VClimateParkheaterPage();
        break;
    case 0x22:
        page = new VClimateTimerAdjustmentPage();
        break;
    case 0x23:
        page = new VClimateTimerConfigPage();
        break;
    case 0x24:
        page = new VClimateTimerRangePage();
        break;
    case 0xa5:
        if (FindPage(scr_id)) return;
        page = new VClimateSeatheaterPopupPage();
        break;
    case 0xee:
        page = new VSystemSetupMainPage();
        break;
    case 0xed:
        page = new VSystemSetupLanguageSelectPage();
        break;
    case 0xe9:
        page = new VSystemSetupAddSpellerLanPage();
        break;
    case 0xef:
        page = new VSystemSetupScreensetupPage();
        break;
    case 0xeb:
        page = new VSystemSetup_FactorySetupPage();
        break;
    case 0xf0:
        page = new VSystemSetupSystemInforPage();
        break;
    case 0xf1:
        page = new VSystemSetup_UnitsPage();
        break;
    case 0xf2:
        page = new VSystem_Time_Date_SettingsPage();
        break;
    case 0xf3:
        page = new VSystem_TimeAdjustPage();
        break;
    case 0xe7:
        page = new VSystem_DateAdjustPage();
        break;
    case 0xec:
        page = new VSysteminternalVersionInforPage();
        break;
    case 0xea:
        page = new VSystemCopyrightsPage();
        break;
    case 0x0b:
        page = new VCarFactorySetupPage();
        break;
    case 0x0c:
        page = new VCarFsgOperate();
        break;
    case 0x0f:
        page = new VCarOpenClosePage();
        break;
    case 0x10:
        page = new VCarPdcSetupPage();
        break;
    case 0x11:
        page = new VCarPersonalMain();
        break;
    case 0x12:
        page = new VCarPersonalEditCopy();
        break;
    case 0x13:
        page = new VCarPersonalEditMain();
        break;
    case 0x09:
        page = new VCarDriveAssistantPage();
        break;
    case 0x0d:
        page = new VCarIndividualProfileSetupPage();
        break;
    case 0x14:
        page = new VCarPersonalTextSpeller();
        break;
    case 0x15:
        page = new VCarSeatSettingPage();
        break;
    case 0x18:
        page = new VCarSightPage();
        break;
    case 0x1a:
        page = new VCarOpsPage();
        break;
    case 0x1b:
        page = new VCarTireMainPage();
        break;
    case 0x58:
        page = new VCarLightSetupPage();
        break;
    case 0xb1:
        page = new VConfirmPersonalCommonPop();
        break;
    case 0xb2:
        page = new VConfirmPersonalAssignKeyPop();
        break;
    case 0xb3:
        page = new VConfirmCarSetupPersonalOff();
        break;
    case 0xe6:
        page = new VSoundSetupMain();
        break;
    case 0xfe:
        page = new VSoundVolumeSetup();
        break;
    case 0xf6:
        page = new VToneSetupFaderBalance();
        break;
    case 0xf7:
        page = new VToneSetupTMB();
        break;
    case 0xde:
        page = new VSoundNormalVolumePopupPage();
        break;
    case kScrTunerSetup:
        page = new VTunerSetupPage();
        break;
    case kScrStationList:
        page = new VTunerStationListPage();
        break;
    case kScrStationUpdate:
        page = new VTunerStationUpdatePage();
        break;
    case kScrTunerStorePreset:
        page = new VTunerStorePresetPage();
        break;
    case kScrPopupCom:
        page = new vpopup_com();
        break;
    case kScrMediaError:
        // Any entry with screen 0x51 is reused, like screen 4.
        for (int i = 0; i < kLayerCount; ++i) {
            if (m_layers[i].scr_id == kScrMediaError) reuse = true;
        }
        if (!reuse) page = new VSystemMediaErrorPopupPage();
        break;
    case kScrMediaErrorNoFiles:
        page = new VConfirmMediaErrorNoFiles();
        break;
    case kScrBtActiveCall:
        page = new vmedia_btactivecall_pop();
        break;
    case kScrMixRepeatSubfolder:
        page = new VComfirmMixRepeatSubfolder();
        break;
    case kScrCdDeviceError:
        page = new VSystemMediaCDDeviceErrorPopupPage();
        break;
    case kScrMediaLoading:
        page = new VSystemMediaLoadingPopupPage();
        break;
    case kScrNoAudioFiles:
        if (FindPage(scr_id)) return;
        page = new VSystemMediaNoAudioFilesPopupPage();
        break;
    case kScrSdDeviceError:
        page = new VSystemMediaSDDeviceErrorPopupPage();
        break;
    case kScrUsbDeviceError:
        page = new VSystemMediaUSBDeviceErrorPopupPage();
        break;
    case 0x7e:
        page = new VSystemPopupAlertSystemTemperatureWarningDisplayPage();
        break;
    case 0x93:
        page = new VSystemPopupAlertSystemBatteryLowShutdownPage();
        break;
    case 0x94:
        page = new VSystemPopupAlertSystemClimateErrorPage();
        break;
    case 0x95:
        for (int i = 0; i < kLayerCount; ++i) {
            if (m_layers[i].scr_id == 0x95) reuse = true;
        }
        if (!reuse) page = new VSystemPopupAlertsystemOpsErrorPage();
        break;
    case 0x96:
        page = new VSystemPopupAlertSystemSpellerDisclaimer1Page();
        break;
    case 0x97:
        for (int i = 0; i < kLayerCount; ++i) {
            if (m_layers[i].scr_id == 0x97) reuse = true;
        }
        if (!reuse) page = new VSystemPopupAlertSystemSpellerDisclaimer2Page();
        break;
    case 0x98:
        page = new VSystemPopupAlertSystemTemperatureWarningPage();
        break;
    case 0xbe:
        page = new VSystemPopupConfirmSystemBatteryLowShutdownPopupPage();
        break;
    case 0xbf:
        page = new VSystemPopupConfirmSystemTemperatureWarningCDPage();
        break;
    case 0xd9:
        page = new VSafecodeIncorrectPopupPage();
        break;
    case 0xda:
        page = new VSafecodeLockedPopupPage();
        break;
    case 0xdb:
        page = new VSafecodeUnlockAssemblyLinePopupPage();
        break;
    case 0xe8:
        if (FindPage(scr_id)) return;
        page = new VSystemSafecodeInputPage();
        break;
    case 0x74:
        page = new vCarSetupPersnalOperationPop();
        break;
    case 0x9f:
        for (int i = 0; i < kLayerCount; ++i) {
            if (m_layers[i].scr_id == 0x9f) reuse = true;
        }
        if (!reuse) page = new VCarFpaPage();
        break;
    case 0xa0:
        page = new VCarTireCalcResultPage();
        break;
    case 0xa2:
        page = new VCarTireTpmsConfirmPage();
        break;
    case 0xa4:
        page = new vClimateFunctionfailure();
        break;
    case 0xa6:
        page = new vClimateSetUpNotAvailable();
        break;
    case 0xb4:
        page = new VConfirmFpaSettingsResetPop();
        break;
    case 0xb6:
        page = new VConfirmPersonalSafetyPop();
        break;
    case 0xc4:
        page = new vInfoFpaAvailable();
        break;
    case 0x90:
        page = new VPhoneDialFailedPop();
        break;
    case 0x91:
        page = new VAlertPhoneNoLinePop();
        break;
    case 0xb7:
        page = new VPhoneFavoriteDelPop();
        break;
    case 0xb8:
        page = new VPhoneFavoriteDelAllPop();
        break;
    case 0xba:
        page = new VPhoneProfileDelPop();
        break;
    case 0xbb:
        page = new VPhoneProfileDelAllPop();
        break;
    case 0xc0:
        page = new VInfoBatteryWarnPop();
        break;
    case 0xc1:
        page = new VInfoContactAvailablePop();
        break;
    case 0xc2:
        page = new VInfoContactIncompletePop();
        break;
    case 0xc3:
        page = new VInfoServConnLostPop();
        break;
    case 0xc5:
        page = new VInfoPhoneUserConnectPop();
        break;
    case 0xc6:
        page = new VVoicedialerror();
        break;
    case 0xc7:
        page = new vvoicedialnotsupported();
        break;
    case 0xdc:
        page = new VTempDoNotForgetPhonePop();
        break;
    case 0xd5:
        page = new VProgressPersonalWaitPop();
        break;
    case 0xd6:
        page = new VProgressPersonalKeyAssignWaitPop();
        break;
    case 0x75:
        page = new VBTBondingSSPPop();
        break;
    case 0x76:
        page = new VBTExtReqPop();
        break;
    case 0x79:
        page = new VBTBondingSuccessPop();
        break;
    case 0xa7:
        page = new VDelPairingDevicePop();
        break;
    case 0xa8:
        page = new VDelAllPairingDevicePop();
        break;
    case 0xa9:
        page = new VConContactFailurePop();
        break;
    case 0xaa:
        page = new VBTDisableA2dpPop();
        break;
    case 0xab:
        page = new VBTDisableEnginePop();
        break;
    case 0xad:
        page = new VBTHelpPop();
        break;
    case 0xae:
        page = new VBTIntReqOverwritePop();
        break;
    case 0xbc:
        page = new VConfirmProfileDisconnPop();
        break;
    case 0xcf:
        page = new VProgressPKReqPop();
        break;
    case 0xd0:
        page = new VBTBondingPkVerifyPop();
        break;
    case 0xd1:
        page = new VProgressSSPEnterPop();
        break;
    case 0xd2:
        page = new VProgressBTEstBondPop();
        break;
    case 0xd3:
        page = new VProgressBTEstConnPop();
        break;
    case 0xd4:
        page = new VProgressBTServReqPop();
        break;
    case 0xd7:
        page = new VProgressWaitingPop();
        break;
    case 0x80:
        page = new VAlertBTA2DPNotEnabledPop();
        break;
    case 0x81:
        page = new VAlertBTBondingCarDrivePop();
        break;
    case 0x82:
        page = new VAlertGeneralErrorPop();
        break;
    case 0x83:
        page = new VAlertPairGeneralErrorPop();
        break;
    case 0x84:
        page = new VAlertPairPKErrPop();
        break;
    case 0x85:
        page = new VAlertPairTimeoutPop();
        break;
    case 0x86:
        page = new VAlertBondingServiceErrorPop();
        break;
    case 0x87:
        page = new VAlertConnGeneralErrPop();
        break;
    case 0x88:
        page = new VAlertBTConnectUserAbortPop();
        break;
    case 0x89:
        page = new VAlertDenyRoleChangePop();
        break;
    case 0x8a:
        page = new VAlertProfileDelAllFailedPop();
        break;
    case 0x8b:
        page = new VAlertPairingDeletingFailedPop();
        break;
    case 0x8c:
        page = new VAlertProfileDisconnPop();
        break;
    case 0x99:
        page = new VBTBondingUserAbortPop();
        break;
    case 0x9a:
        if (HasScreenEntry(0x9a)) return;
        page = new VBTConnUserAbortPop();
        break;
    case 0x9b:
        page = new VBTEngineNotDisabledPop();
        break;
    case 0x9c:
        page = new VBTEngineNotEnabledPop();
        break;
    case 0x9d:
        page = new VBTProfileNotAvailablePop();
        break;
    case 0x9e:
        page = new VBTScontactErrorPop();
        break;
    case 0x05:
        if (FindPage(scr_id)) return;
        page = new VBtProfileSelectionPage();
        break;
    case 0x06:
        if (FindPage(scr_id)) return;
        page = new VPhoneMainDialPage();
        break;
    case 0x07:
        if (FindPage(scr_id)) return;
        page = new VBtSearchResultPage();
        break;
    case 0x5d:
        if (FindPage(scr_id)) return;
        page = new VPhoneSetupBluetoothSetupMainPage();
        break;
    case 0x5e:
        if (FindPage(scr_id)) return;
        page = new VPhoneCallStackPage();
        break;
    case 0x5f:
        if (FindPage(scr_id)) return;
        page = new VPhoneCallStackUpdatePage();
        break;
    case 0x60:
        if (FindPage(scr_id)) return;
        page = new VPhoneContactPage();
        break;
    case 0x61:
        if (FindPage(scr_id)) return;
        page = new VPhoneContactUpdatePage();
        break;
    case 0x63:
        if (FindPage(scr_id)) return;
        page = new VPhoneMainPage();
        break;
    case 0x64:
        if (FindPage(scr_id)) return;
        page = new VEditFavoritePage();
        break;
    case 0x65:
        if (FindPage(scr_id)) return;
        page = new VPhoneSetupInternalRingTonePage();
        break;
    case 0x66:
        if (FindPage(scr_id)) return;
        page = new VPhoneSetupPage();
        break;
    case 0x67:
        if (FindPage(scr_id)) return;
        page = new VPairedDevicesPage();
        break;
    case 0x68:
        if (FindPage(scr_id)) return;
        page = new VProfileDelPage();
        break;
    case 0x69:
        if (FindPage(scr_id)) return;
        page = new VPhoneSetupProfilePage();
        break;
    case 0x6a:
        if (FindPage(scr_id)) return;
        page = new VPhoneSetupSelection();
        break;
    case 0x6c:
        if (FindPage(scr_id)) return;
        page = new VPhoneVoiceDialPage();
        break;
    case 0x7a:
        if (FindPage(scr_id)) return;
        page = new vPhoneCallExt();
        break;
    case 0x8d:
        if (FindPage(scr_id)) return;
        page = new VInfoScontactErrGeneralPop();
        break;
    case 0x8e:
        if (FindPage(scr_id)) return;
        page = new VBTSwdlErrorPop();
        break;
    case 0x8f:
        if (FindPage(scr_id)) return;
        page = new VPhoneActiveCallHandoverPop();
        break;
    case 0x92:
        if (FindPage(scr_id)) return;
        page = new VPhoneNotInstalledPop();
        break;
    case 0xac:
        if (FindPage(scr_id)) return;
        page = new VBTEnableA2dpPop();
        break;
    case 0xaf:
        if (FindPage(scr_id)) return;
        page = new vconfirmbtswdlinprogress();
        break;
    case 0xb0:
        if (FindPage(scr_id)) return;
        page = new VConfirmBTUnableConnectA2dp();
        break;
    case 0xb9:
        if (FindPage(scr_id)) return;
        page = new VIncomingCallPop();
        break;
    case 0xbd:
        if (FindPage(scr_id)) return;
        page = new VConfirmProfileUnableConnectPop();
        break;
    case 0xf5:
        if (FindPage(scr_id)) return;
        page = new VKeypad_TextSpellerSetupPage();
        break;
    case 0xe0:
        page = new VService_FMAMMonitorsMainPage();
        break;
    case 0xe1: {
        VService_ModeFMAMSelectreleaseMainPage* existing_service =
            dynamic_cast<VService_ModeFMAMSelectreleaseMainPage*>(FindPage(0xe1));
        STDPlusLogicalControlLibrary::VCursorLogic::Instance()->ClearCursor(true);
        if (existing_service && existing_service->GetTitleType() == 0 &&
            VServiceData::Instance()->GetShowPageMode() != 2) {
            return;
        }
        page = new VService_ModeFMAMSelectreleaseMainPage();
        break;
    }
    case 0xe2:
        for (int i = 0; i < kLayerCount; ++i) {
            if (m_layers[i].scr_id == 0xe2) reuse = true;
        }
        if (!reuse) page = new VService_SWDLAllShowPage();
        break;
    case 0xe3:
        page = new VService_SWDLDownloadProgressPage();
        break;
    case 0xe4:
        for (int i = 0; i < kLayerCount; ++i) {
            if (m_layers[i].scr_id == 0xe4) reuse = true;
        }
        if (!reuse) page = new VService_SWDLMainPage();
        break;
    case 0xe5:
        page = new VService_SWDLRebootPage();
        break;
    case 0x25:
        page = new vdiag_displaytest();
        break;
    case 0x59:
        page = new vdiag_mqb_displaytest();
        break;
    case 0x27:
        if (HasScreenEntry(0x27)) return;
        page = new VEol_TestPage();
        break;
    case 0x28:
        page = new VEolTouchPanelTestPage();
        break;
    case 0x39:
        page = new VETMMainPage();
        break;
    case 0x4e:
        page = new VETMVersionMainPage();
        break;
    case 0x4d:
        page = new VETMVersionHMIPage();
        break;
    case 0x3e:
        page = new VETMSoftwarePage();
        break;
    case 0x2a:
        page = new VETMAudioFwPage();
        break;
    case 0x2b:
        page = new VETMAudioManagePage();
        break;
    case 0x2c:
        page = new VETMAudioVolumePage();
        break;
    case 0x3f:
        page = new VETMSoundSettingPage();
        break;
    case 0x3d:
        page = new VETMRadioMonitorPage();
        break;
    case 0x47:
        page = new VETMTunerMonitorPage();
        break;
    case 0x48:
        page = new VETMTunerSpellerPage();
        break;
    case 0x49:
        page = new VETMTunerSetupMainPage();
        break;
    case 0x4a:
        page = new VETMTunerSpecialSetupPage();
        break;
    case 0x4b:
        page = new VETMAdjustValuerPage();
        break;
    case 0x4c:
        page = new VETMTunerTimerInfoPage();
        break;
    case 0x34:
        page = new VETMHardwareMainPage();
        break;
    case 0x35:
        page = new VETMHwMicrophonePage();
        break;
    case 0x36:
        page = new VETMHardwarePartsPage();
        break;
    case 0x37:
        page = new VETMHmiLookFeelPage();
        break;
    case 0x38:
        page = new VETMHmiPicViewPage();
        break;
    case 0x42:
        page = new VETMDriveLevelSpellerPage();
        break;
    case 0x43:
        page = new VETMPowerManagerPage();
        break;
    case 0x44:
        page = new VETMPowerSpellerPage();
        break;
    case 0x46:
        page = new VETMTouchScreenTestPage();
        break;
    case 0x2d:
        page = new VETMBtDeviceInfoPage();
        break;
    case 0x2e:
        page = new VETMBtDevicesPage();
        break;
    case 0x2f:
        page = new VETMBtErrorLogPage();
        break;
    case 0x30:
        page = new VETMCarDiagMainPage();
        break;
    case 0x31:
        page = new VETMCarMuCodePage();
        break;
    case 0x3a:
        page = new VETMMediaFileInfoPage();
        break;
    case 0x3b:
        page = new VETMMediaMonitorPage();
        break;
    case 0x40:
        page = new VETMSwBtMainPage();
        break;
    case 0x41:
        page = new VETMSwCarMainPage();
        break;
    case 0x45:
        page = new VETMSwTelMainPage();
        break;
    case 0x29:
        page = new VETMAndroidAutoMain();
        break;
    case 0x32:
        page = new VETMCarPlay();
        break;
    case 0x33:
        page = new VETMDevicesPreferenceStatusPage();
        break;
    case 0x3c:
        page = new VETMMirrorLink_Main();
        break;
    default:
        // A screen in kPhase2PageScreens without a case here is a bug.
        log_simple("ERROR", " ==== HMI ==== ERROR: VPageManager::ShowPage: no page class for phase-2 screen %d",
                   scr_id);
        return;
    }

    VBasePage* existing = FindPage(scr_id);
    if (reuse && existing) {
        if (scr_id == 0xe2) {
            if (VService_SWDLAllShowPage* swdl = dynamic_cast<VService_SWDLAllShowPage*>(existing)) {
                swdl->RefreshOnReuse();
            }
        } else if (scr_id == 0xe4) {
            if (VService_SWDLMainPage* swdl = dynamic_cast<VService_SWDLMainPage*>(existing)) {
                swdl->RefreshOnReuse();
            }
        }
        if (!hmi_wrapper_igdt_is_page_shown(scr_id)) ShowIgdtScreen(scr_id);
        return;
    }
    if (page) page->Start();
}

// 0x0002fc28 VPageManager::ForceShowPage
void VPageManager::ForceShowPage(uint8_t scr_id) {
    QMutexLocker lock(&m_mutex);
    m_force_show = true;
    const uint8_t layer = IgdtScreenLayer(g_igdtTablesVw, scr_id);
    if (scr_id == kScrTuner && layer < kLayerCount && m_layers[layer].scr_id == kScrTuner) {
        // The tuner is still on its layer: keep the page, only re-show it.
        if (VTunerMainPage* tuner = dynamic_cast<VTunerMainPage*>(FindPage(kScrTuner))) {
            tuner->ShowManualTuneBar(false);  // 0x0011e280(page, 0)
            tuner->HidePushUp();              // 0x0011e434
            if (!hmi_wrapper_igdt_is_page_shown(kScrTuner)) ShowIgdtScreen(kScrTuner);
        }
    } else if (scr_id == 0x63 && layer < kLayerCount && m_layers[layer].scr_id == 0x63) {
        // Stock 0x0002fc28: phone main (0x63) stays on its layer and only re-shows.
        // TODO(phase3): VAudioProxy::CheckPhoneAudioMode (0x000475e8) when a call is active.
        if (!hmi_wrapper_igdt_is_page_shown(0x63)) ShowIgdtScreen(0x63);
    } else {
        ShowPage(scr_id);
    }
    RemovePagesAbove(layer);
    m_force_show = false;
}

// Helper for RemoveHighestPriorityPage (stock 0x0002bcec takes scr_id).
void VPageManager::RemovePagesAboveScreen(uint8_t scr_id) {
    QMutexLocker lock(&m_mutex);
    m_force_show = true;
    RemovePagesAbove(IgdtScreenLayer(g_igdtTablesVw, scr_id));
    m_force_show = false;
}

// 0x0002bcec VPageManager::RemoveHighestPriorityPage
void VPageManager::RemoveHighestPriorityPage() {
    QMutexLocker lock(&m_mutex);
    if (m_layers[0].active && m_layers[0].scr_id != kNoScreen) {
        RemovePagesAboveScreen(m_layers[0].scr_id);
        return;
    }
    if (m_top > 0 && m_top < kLayerCount && m_layers[m_top].active && m_layers[m_top].page) {
        const uint8_t top_scr = m_layers[m_top].scr_id;
        m_layers[m_top].page->Stop();
        if (m_layers[m_top].active && m_layers[m_top].scr_id == top_scr) {
            RemovePage(top_scr);
        }
    }
}

// 0x0002b7cc VPageManager::RemovePagesAbove
void VPageManager::RemovePagesAbove(uint8_t layer) {
    QMutexLocker lock(&m_mutex);
    if (m_top <= layer) return;
    const VDisplayProxy* display = VDisplayProxy::Instance();
    uint8_t new_top = layer;
    for (unsigned i = layer + 1u; i <= m_top; ++i) {
        const Entry& e = m_layers[i];
        // Popups (and screen 0x6c) stay above the shown page.
        if (display->IsPopupScreen(e.scr_id) || e.scr_id == kScrKeepOnForce) {
            new_top = (uint8_t)i;
            continue;
        }
        if (display->GetSafeCodeLockState() == 1 && VAppConnectProxy::Instance()->GetRegionMode() == 2 &&
            (e.scr_id == 0xe8 || e.scr_id == 0xda || e.scr_id == 0xd9 || e.scr_id == 0xdb)) {
            new_top = (uint8_t)i;
            continue;
        }
        if (e.active && e.page) e.page->Stop();
    }
    m_top = new_top;
}

// 0x0002b428 VPageManager::ClosePage
void VPageManager::ClosePage(uint8_t scr_id) {
    VBasePage* page = FindPage(scr_id);
    if (page) {
        page->Stop();
        return;
    }
    if (scr_id == kScrUnsupportedPopup) {
        // TODO(phase3): VDisplayProxy 0x000516f8(300).
    }
}

// 0x0002b64c VPageManager::RemoveAllPage
void VPageManager::RemoveAllPage() {
    QMutexLocker lock(&m_mutex);
    if (m_top >= kLayerCount) return;
    for (int i = m_top; i >= 0; --i) {
        if (m_layers[i].active && m_layers[i].page) m_layers[i].page->Stop();
    }
    m_top = 0;
}

// 0x0002c070 VPageManager::ShowIgdtScreen
void VPageManager::ShowIgdtScreen(uint8_t scr_id) {
    VPowerProxy* power = VPowerProxy::Instance();
    const uint8_t state = power->GetPowerState();
    if (scr_id == kScrTuner || scr_id == 0x52 || scr_id == 10 || scr_id == 0xee || scr_id == 99) {
        // Main screens show in the run states, under popups, or after a
        // phone / remote wake-up.
        const bool run = state == 3 || state == 6 || state == 0x0b || state == 0x0c;
        if (!run && !IsScreenInStack(scr_id)) {
            // TODO(phase3): with popups queued (VDisplayProxy +0x54,
            // 0x00050eb8) the screen shows unless popup 0x0e is up; phase 2
            // never queues one.
            if (power->GetRemoteWakeFlag() == 0 && power->GetPhoneWakeFlag() == 0) return;
        }
    } else if (scr_id == 0x5c) {
        if (state != 7) return;
    } else if (scr_id == kScrUnsupportedPopup) {
        if (state != 7 && state != 2) return;
    }
    hmi_wrapper_igdt_show_screen(scr_id);
}

// 0x0002c1b4 VPageManager::InsertPage
bool VPageManager::InsertPage(uint8_t scr_id, int mode, uint8_t layer, VBasePage* page) {
    (void)mode;
    if (!page || layer >= kLayerCount) return false;
    QMutexLocker lock(&m_mutex);
    page->SetScreenId(scr_id);
    // TODO(phase3): App-Connect base-screen notice (0x0034860c -> 0x00347e10
    // before, 0x00347f30 after).
    m_inserting = layer;
    Entry& e = m_layers[layer];
    VBasePage* old = e.page;
    bool stop_old_after = false;
    if (old) {
        if (layer < m_top || e.scr_id == scr_id) {
            if (old != page) old->Stop();
        } else if (layer == m_top) {
            // The old top page is stopped once the new one is shown.
            m_saved = e;
            stop_old_after = true;
        } else {
            stop_old_after = true;
        }
    }
    m_inserting = 0;
    e.page = page;
    e.scr_id = scr_id;
    e.active = true;
    if (m_top < layer) {
        if (m_layers[m_top].page) m_layers[m_top].page->Pause();
        m_top = layer;
    } else if (layer < m_top) {
        page->SetActive(false);
    }
    // TODO(phase3): 0x000a610c(0x000a6278(), top screen): key focus screen.
    ShowIgdtScreen(scr_id);
    if (stop_old_after) old->Stop();
    return true;
}

// 0x0002b4ac VPageManager::RemovePage
bool VPageManager::RemovePage(uint8_t scr_id) {
    QMutexLocker lock(&m_mutex);
    if (m_top >= kLayerCount) return false;
    Entry* target = 0;
    if (m_layers[m_top].scr_id == scr_id) {
        target = &m_layers[m_top];
        if (m_inserting == 0 && m_top != 0) {
            // Resume the next active page below the removed top.
            int below = m_top - 1;
            while (below >= 0 && !m_layers[below].active) --below;
            if (below >= 0 && m_layers[below].page) {
                m_layers[below].page->Resume();
                m_top = (uint8_t)below;
            } else {
                m_top = 0;
            }
        }
    } else if (m_saved.scr_id == scr_id) {
        target = &m_saved;
    } else {
        const int i = FindEntry(scr_id);
        if (i < 0) return false;
        target = &m_layers[i];
    }
    if (!target->page || !target->active || target->scr_id != scr_id) return false;
    target->active = false;
    delete m_deferred_delete;
    m_deferred_delete = target->page;
    target->page = 0;
    target->scr_id = kNoScreen;
    return true;
}

// 0x0002ba34 VPageManager::OnTouchEvent
void VPageManager::OnTouchEvent(int32_t x, int32_t y, int raw_type) {
    QMutexLocker lock(&m_mutex);
    if (m_top >= kLayerCount) return;
    for (int i = m_top; i >= 0; --i) {
        if (m_layers[i].active && m_layers[i].page) m_layers[i].page->TouchScreenHandler(x, y, raw_type);
    }
}

// 0x0002b6b0 VPageManager::OnIgdtTouchEvent
void VPageManager::OnIgdtTouchEvent(uint32_t tag, const IgdtTouchEvent& ev) {
    QMutexLocker lock(&m_mutex);
    if (m_top >= kLayerCount) return;
    for (int i = m_top; i >= 0; --i) {
        VBasePage* page = m_layers[i].page;
        if (m_layers[i].active && page && page->DispatchIgdtTouch(tag, ev)) return;
    }
}

// Stock's by-value entry 0x0002b97c only passes &msg on to this body.
// DEVIATION: stock 0x0002b910 walks the layers unlocked; ours holds the page mutex like the other fan-outs.
// 0x0002b910 VPageManager::DispatchMsg
void VPageManager::DispatchMsg(const DISPLAY_MSG& msg) {
    QMutexLocker lock(&m_mutex);
    if (m_top >= kLayerCount) return;
    if (m_force_show) return;
    for (int i = m_top; i >= 0; --i) {
        if (m_layers[i].active && m_layers[i].page) m_layers[i].page->OnReceiveMsg(msg);
    }
}

// 0x0002bb00 VPageManager::UpdateHeadline
void VPageManager::UpdateHeadline(int ticks) {
    (void)ticks;
    QMutexLocker lock(&m_mutex);
    if (m_top >= kLayerCount) return;
    for (int i = m_top; i >= 0; --i) {
        if (m_layers[i].active && m_layers[i].page) m_layers[i].page->UpdateHeadlineDisplay();
    }
}
