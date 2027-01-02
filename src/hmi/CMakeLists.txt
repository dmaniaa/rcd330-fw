cmake_minimum_required(VERSION 3.20)

# Recreated opt/hmi (firmware 5624). Configure via tools/build_hmi.sh, which
# fetches the third-party headers and passes cmake/zig-armv7-toolchain.cmake.
project(rcd330_hmi LANGUAGES C CXX)

# Our qconfig.h must win over the Qt tree's forwarder for <QtCore/qconfig.h>.
set(RCD330_QT_CONFIG_DIR "${CMAKE_BINARY_DIR}/qt_config")
configure_file(third_party/qt/qconfig.h "${RCD330_QT_CONFIG_DIR}/QtCore/qconfig.h" COPYONLY)

add_library(rcd330_qtcore SHARED IMPORTED)
set_target_properties(rcd330_qtcore PROPERTIES
    IMPORTED_LOCATION "${RCD330_SYSROOT}/usr/lib/libQtCore.so.4")
target_include_directories(rcd330_qtcore SYSTEM INTERFACE
    "${RCD330_QT_CONFIG_DIR}"
    "${RCD330_QT474_DIR}/include")
# Release Qt usage like stock: without QT_NO_DEBUG, SIGNAL()/SLOT() call
# qFlagLocation(), which no stock binary imports.
target_compile_definitions(rcd330_qtcore INTERFACE QT_NO_DEBUG)

add_library(rcd330_osal SHARED IMPORTED)
set_target_properties(rcd330_osal PROPERTIES
    IMPORTED_LOCATION "${RCD330_SYSROOT}/opt/lib/libOSAL.so.1")

# Vivante GPU stack, linked by soname like stock (DT_NEEDED libGAL.so,
# libEGL.so.1, libGLESv2.so.2). The real libraries, not the QEMU shim that
# the staged rootfs installs as libEGL.so.1 / libGLESv2.so.2.
foreach(lib GAL:libGAL-fb.so EGL:libEGL-fb.so GLESv2:libGLESv2-fb.so.2.0.0)
    string(REPLACE ":" ";" parts "${lib}")
    list(GET parts 0 name)
    list(GET parts 1 file)
    add_library(rcd330_${name} SHARED IMPORTED)
    set_target_properties(rcd330_${name} PROPERTIES IMPORTED_LOCATION "${RCD330_SYSROOT}/usr/lib/${file}")
endforeach()

# FreeType: the device libfreetype.so.6 (2.4.8), compiled against the
# matching 2.4.8 headers fetched by tools/build_hmi.sh.
add_library(rcd330_freetype SHARED IMPORTED)
set_target_properties(rcd330_freetype PROPERTIES
    IMPORTED_LOCATION "${RCD330_SYSROOT}/usr/lib/libfreetype.so.6")
target_include_directories(rcd330_freetype SYSTEM INTERFACE "${RCD330_FT248_DIR}/include")

add_library(rcd330_vmf_client SHARED IMPORTED)
set_target_properties(rcd330_vmf_client PROPERTIES
    IMPORTED_LOCATION "${RCD330_SYSROOT}/opt/lib/libvmf_client.so")

add_library(rcd330_ts SHARED IMPORTED)
set_target_properties(rcd330_ts PROPERTIES
    IMPORTED_LOCATION "${RCD330_SYSROOT}/usr/lib/libts-1.0.so.0")

# Host-built Qt 4.7.4 moc (output revision 62) so Q_OBJECT code avoids Qt 4.8+
# symbols absent from the device libQtCore.so.4.
if(NOT RCD330_MOC_EXECUTABLE OR NOT EXISTS "${RCD330_MOC_EXECUTABLE}")
    message(FATAL_ERROR "RCD330_MOC_EXECUTABLE must point to host Qt 4.7.4 moc; configure via tools/build_hmi.sh")
endif()

function(hmi_wrap_cpp out_var)
    set(_moc_dir "${CMAKE_CURRENT_BINARY_DIR}/moc")
    file(MAKE_DIRECTORY "${_moc_dir}")
    set(_out "${${out_var}}")
    foreach(_hdr IN LISTS ARGN)
        get_filename_component(_abs_hdr "${_hdr}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        file(RELATIVE_PATH _rel_hdr "${CMAKE_CURRENT_SOURCE_DIR}" "${_abs_hdr}")
        string(REGEX REPLACE "\\.[^.]+$" "" _rel_stem "${_rel_hdr}")
        string(REPLACE "/" "_" _rel_flat "${_rel_stem}")
        set(_moc_cpp "${_moc_dir}/moc_${_rel_flat}.cpp")
        add_custom_command(
            OUTPUT "${_moc_cpp}"
            COMMAND "${RCD330_MOC_EXECUTABLE}"
                -DQT_NO_DEBUG
                "-I${RCD330_QT_CONFIG_DIR}"
                "-I${RCD330_QT474_DIR}/include"
                "-I${CMAKE_CURRENT_SOURCE_DIR}"
                "${_abs_hdr}"
                -o "${_moc_cpp}"
            DEPENDS "${_abs_hdr}" "${RCD330_MOC_EXECUTABLE}"
            COMMENT "Running Qt 4.7.4 moc on ${_rel_hdr}"
            VERBATIM)
        list(APPEND _out "${_moc_cpp}")
    endforeach()
    set(${out_var} "${_out}" PARENT_SCOPE)
endfunction()

# Tables generated from stock .rodata by tools/build_hmi.sh (src/hmi/tools).
if(NOT RCD330_GEN_DIR OR NOT EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp"
   OR NOT EXISTS "${RCD330_GEN_DIR}/strings_vw.cpp")
    message(FATAL_ERROR "RCD330_GEN_DIR must hold igdt_tables_vw.cpp and strings_vw.cpp; configure via tools/build_hmi.sh")
endif()

set(HMI_MOC_SOURCES)
hmi_wrap_cpp(HMI_MOC_SOURCES
    service/utility/vbasetask.h
    control_logic/vcontroltask.h
    control_logic/subsystem/pss/vpssretrytimer.h
    control_logic/subsystem/display/vdisplayproxy.h
    control_logic/input/vkeydriver.h
    control_logic/input/vknobdriver.h
    display/multitouch/vmultitouch.h
    display/igdt/extend/igdt_wrapper.h
    display/controls/controlbase/itembase.h
    display/controls/controlbase/complexcontrol.h
    display/controls/controlbase/buttonbase.h
    display/controls/controlbase/igdtbuttonbase.h
    display/controls/controlbase/listcommon.h
    display/controls/controlbase/listbase.h
    display/controls/controlbase/sliderengine.h
    display/controls/controlbase/listelem.h
    display/controls/controlparts/igdtimageitem.h
    display/controls/controlparts/igdttextitem.h
    display/controls/controlparts/compositeitem.h
    display/controls/controlparts/igdtbutton.h
    display/controls/controlparts/slider.h
    display/controls/controlparts/vexpandbuttonctrl.h
    display/controls/controlparts/vigdtexpandsliderctrl.h
    display/controls/controlparts/dynamiclist.h
    display/controls/controlparts/staticlist.h
    display/controls/controlparts/vcompositetextctrl.h
    display/controls/controlparts/vdynamicbutton.h
    display/controls/controlparts/vdropdownctrl.h
    display/controls/controlparts/vdynamicitem.h
    display/controls/controlparts/vloadingctrl.h
    display/controls/controlparts/vmediabrwlistbtnctrl.h
    display/controls/controlparts/vpopuploading.h
    display/controls/controlparts/vmediabrwlistbtnctrl.h
    display/controls/controlparts/vplaylistbuttonctrl.h
    display/controls/controlparts/vstateiconchangbuttonctr.h
    display/controls/controlparts/vpopuploading.h
    display/controls/controlparts/vmultitextctrl.h
    display/controls/controlparts/velasticctrl.h
    display/controls/controlparts/vmoveableitem.h
    display/controls/controlparts/vswitcherctrl.h
    display/controls/controlparts/vtunerpresetsbar.h
    display/controls/controlparts/vlpushupctrl.h
    display/controls/controlparts/vstationlistbtnctrl.h
    display/controls/controlparts/vselectbuttonctrl.h
    display/controls/controlparts/vfpabtnctrl.h
    display/controls/controlparts/vcallinteractivectrl.h
    display/controls/controlparts/vcallstacklistbuttonctrl.h
    display/controls/controlparts/veditfavoritebuttonctrl.h
    display/controls/controlparts/vigdteditfieldctrl.h
    display/controls/controlparts/vkeypadctrl.h
    display/controls/controlparts/vpaireddevicebuttonctrl.h
    display/controls/controlparts/vphonecontactlistbuttonctrl.h
    display/controls/controlparts/vphonecontactlistctrl.h
    display/controls/controlparts/vsearchresultbuttonctrl.h
    display/controls/controlparts/vwidthvariablebuttonctrl.h
    display/controls/controlparts/vwithassociatectrl.h
    display/controls/controlparts/scrollbarcontrol.h
    display/page/base/basepage.h
    display/page/base/pagemanager.h
    display/page/base/vpopupmanager.h
    display/page/appconnect/vappnoconnection.h
    display/page/appconnect/vappconnectinfo.h
    display/page/keypad/vkeypad_textspellersetup.h
    display/page/media/vmedia_main_overview.h
    display/page/media/vmediabrwpage.h
    display/page/media/vmedia_bt_setup_device_selection.h
    display/page/media/vmedia_setup.h
    display/page/media/media_popup_text.h
    display/page/media/vmedia_btactivecall_pop.h
    display/page/media/vpopup_com.h
    display/page/phone/vbtprofileselectionpage.h
    display/page/phone/vbtsearchresultpage.h
    display/page/phone/vphonecallstackpage.h
    display/page/phone/vphonecallstackupdatepage.h
    display/page/phone/vphonecontactpage.h
    display/page/phone/vphonecontactupdatepage.h
    display/page/phone/vphonemaindialpage.h
    display/page/phone/vphonemainpage.h
    display/page/system_setup/vsystemsetupmainpage.h
    display/page/system_setup/vsystemsetup_languageselectpage.h
    display/page/system_setup/vsystemsetup_AddSpellerLanpage.h
    display/page/system_setup/vsystemsetup_screensetuppage.h
    display/page/system_setup/vsystemsetup_factorysetuppage.h
    display/page/system_setup/vsystemsetup_systeminforpage.h
    display/page/system_setup/vsystemsetup_unitspage.h
    display/page/system_time_calendar/vsystemsetup_time_date_settings.h
    display/page/system_time_calendar/vsystem_timeadjust.h
    display/page/system_time_calendar/vsystem_dateadjust.h
    display/page/system_setup/vsystemsetup_internalversioninforpage.h
    display/page/system_setup/vsystemsetup_copyrightspage.h
    display/page/service/vservice_fmam_monitors_main.h
    display/page/service/vservice_mode_fmam_selectrelease_main.h
    display/page/service/vservice_swdl_allshow.h
    display/page/service/vservice_swdl_download_progress.h
    display/page/service/vservice_swdl_main.h
    display/page/service/vservice_swdl_reboot.h
    display/page/diag/vdiag_displaytest.h
    display/page/diag/vdiag_mqb_display_test.h
    display/page/eol_test/veol_test.h
    display/page/eol_test/veol_touch_panel_test.h
    display/page/etm/vetmmain.h
    display/page/etm/vetmversionmain.h
    display/page/etm/vetmversionhmi.h
    display/page/etm/vetmsoftware.h
    display/page/etm/vetmaudiofw.h
    display/page/etm/vetmaudiomanage.h
    display/page/etm/vetmaudiovolume.h
    display/page/etm/vetmsoundsetting.h
    display/page/etm/vetmradiomonitor.h
    display/page/etm/vetmtunermonitor.h
    display/page/etm/vetmtunerspeller.h
    display/page/etm/vetmtunersetupmain.h
    display/page/etm/vetmtunerspecialsetup.h
    display/page/etm/vetmadjustvalue.h
    display/page/etm/vetmtunertimerinfo.h
    display/page/etm/vetmhardwaremain.h
    display/page/etm/vetmhwmicrophone.h
    display/page/etm/vetmhwpartspage.h
    display/page/etm/vetmhmilookfeelpage.h
    display/page/etm/vetmhmipicviewerpage.h
    display/page/etm/vetmtouchscreentest.h
    display/page/etm/vetmdrivelevelspeller.h
    display/page/etm/vetmpowermanage.h
    display/page/etm/vetmpowerspeller.h
    display/page/etm/vetmbtdeviceinfo.h
    display/page/etm/vetmbtdevicespage.h
    display/page/etm/vetmbterrorlogpage.h
    display/page/etm/vetmcardiagmainpage.h
    display/page/etm/vetmcarmucodepage.h
    display/page/etm/vetmmediafileinfo.h
    display/page/etm/vetmmediamonitor.h
    display/page/etm/vetmswbtmainpage.h
    display/page/etm/vetmswcarmainpage.h
    display/page/etm/vetmswtelmainpage.h
    display/page/etm/vetmandroidautomain.h
    display/page/etm/vetmcarplay.h
    display/page/etm/vetmdevicespreferencestatus.h
    display/page/etm/vetmirrorlinkmain.h
    display/page/car/vcar_climate.h
    display/page/car/vcar_driveassistant.h
    display/page/car/vcar_fsg_operate.h
    display/page/car/vcar_entry_main.h
    display/page/car/vcar_factorysetuppage.h
    display/page/car/vcar_individual_profile_setup.h
    display/page/car/vcarlightsetuppage.h
    display/page/car/vcar_mfa.h
    display/page/car/vcar_openclose.h
    display/page/car/vcar_ops.h
    display/page/car/vcarpdcsetup.h
    display/page/car/vcarpersonaleditcopy.h
    display/page/car/vcarpersonaleditmain.h
    display/page/car/vcarpersonalmain.h
    display/page/car/vcarpersonaltextspeller.h
    display/page/car/vcar_seat_setting.h
    display/page/car/vcar_service_interval.h
    display/page/car/vcar_sight.h
    display/page/car/vcar_tires.h
    display/page/car/vcarsetuppage.h
    display/page/car/vcarstartstop.h
    display/page/climate/vclimate_pureair.h
    display/page/climate/vClimate_main.h
    display/page/climate/vClimate_setup.h
    display/page/climate/vClimate_parkheater.h
    display/page/climate/vClimate_timer_adjustment.h
    display/page/climate/vClimate_timer_config.h
    display/page/climate/vClimate_timer_range.h
    display/page/climate/vClimate_seatheater_popup.h
    display/page/sound/vsoundsetupmain.h
    display/page/sound/vtonesetuptmb.h
    display/page/sound/vtonesetupfaderbalance.h
    display/page/sound/vsoundvolumesetup.h
    display/page/phone/vphonesetupselection.h
    display/page/phone/vphonevoicedialpage.h
    display/page/phone_setup/veditfavoritepage.h
    display/page/phone_setup/vpaireddevicespage.h
    display/page/phone_setup/vphonesetupbluetoothsetupmainpage.h
    display/page/phone_setup/vphonesetupinternalringtonepage.h
    display/page/phone_setup/vphonesetuppage.h
    display/page/phone_setup/vphonesetupprofilepage.h
    display/page/phone_setup/vprofiledeletepage.h
    display/page/popup/vbtbondingssppop.h
    display/page/popup/vbtbondingsuccesspop.h
    display/page/popup/vbtdisablea2dppop.h
    display/page/popup/vbtdisableenginepop.h
    display/page/popup/vbtenablea2dppop.h
    display/page/popup/vbtextreqpop.h
    display/page/popup/valerta2dpnotenabledpop.h
    display/page/popup/valertbondinggeneralerrorpop.h
    display/page/popup/valertbondingserviceerrorpop.h
    display/page/popup/valertbtbondingcardrivepop.h
    display/page/popup/valertbtconnectuserabortpop.h
    display/page/popup/valertconngeneralerrpop.h
    display/page/popup/valertdenyrolechangepop.h
    display/page/popup/valertpairdelallfailedpop.h
    display/page/popup/valertpairgeneralerrorpop.h
    display/page/popup/valertpairingdeletingfailedpop.h
    display/page/popup/valertpairpkerrpop.h
    display/page/popup/valertpairtimeoutpop.h
    display/page/popup/valertprofiledisconnpop.h
    display/page/popup/valertingphonenolinepop.h
    display/page/popup/vbtbondinguserabort.h
    display/page/popup/vbtconnuserabortpop.h
    display/page/popup/vbtenginenotdisabledpop.h
    display/page/popup/vbtenginenotenabledpop.h
    display/page/popup/vbthelppop.h
    display/page/popup/vbtintreqoverwritepop.h
    display/page/popup/vbtprofilenotavailablepop.h
    display/page/popup/vbtscontacterrorpop.h
    display/page/popup/vbtswdlerrorpop.h
    display/page/popup/vconfirmbtswdlinprogress.h
    display/page/popup/vconfirmbtunableconnecta2dp.h
    display/page/popup/vconfirmcontactfailurepop.h
    display/page/popup/vconfirmmediarcperrornofiles.h
    display/page/popup/vconfirmmixrepeatsubfolder.h
    display/page/popup/vconfirmprofiledisconnpop.h
    display/page/popup/vconfirmprofileunableconnectpop.h
    display/page/popup/vdelallpairingdevicespop.h
    display/page/popup/vdelpairingdevicepop.h
    display/page/popup/vprogressbtbondingpkverifypop.h
    display/page/popup/vprogressbtestbondpop.h
    display/page/popup/vprogressbtestconnpop.h
    display/page/popup/vprogressbtservreqpop.h
    display/page/popup/vprogresspkreqpop.h
    display/page/popup/vprogresssspenterpop.h
    display/page/popup/vprogresswaitingpop.h
    display/page/popup/vconfirmpersonalcommonpop.h
    display/page/popup/vcar_fpa.h
    display/page/popup/vcarconfirmpersonalsafetypop.h
    display/page/popup/vcarfpasettingsreset.h
    display/page/popup/vcarsetuppersonalkeyassign.h
    display/page/popup/vcarsetuppersonaloperationpop.h
    display/page/popup/vcartirecalcresult.h
    display/page/popup/vcartiretpmsconfirm.h
    display/page/popup/vclimatefunctionfailure.h
    display/page/popup/vclimatesetupnotavailable.h
    display/page/popup/vconfirmcarsetuppersonaloff.h
    display/page/popup/vincomingcallpop.h
    display/page/popup/vinfobatterywarningpop.h
    display/page/popup/vinfocontactavailablepop.h
    display/page/popup/vinfocontactincompletepop.h
    display/page/popup/vinfofpaavailable.h
    display/page/popup/vinfophoneuserconnectpop.h
    display/page/popup/vinfoscontacterrgeneralpop.h
    display/page/popup/vinfoservconnlostpop.h
    display/page/popup/vphoneactivecallhandoverpop.h
    display/page/popup/vphonecallextpop.h
    display/page/popup/vphonedialfailedpop.h
    display/page/popup/vphonefavoritedelallpop.h
    display/page/popup/vphonefavoritedelpop.h
    display/page/popup/vphonenotinstalledpop.h
    display/page/popup/vphoneprofiledelallpop.h
    display/page/popup/vphoneprofiledelpop.h
    display/page/popup/vprogresspersonalkeyassignwaitpop.h
    display/page/popup/vprogresspersonalwaitpop.h
    display/page/popup/vsafecodeincorrectpopuppage.h
    display/page/popup/vsafecodelockedpopuppage.h
    display/page/popup/vsafecodeunlockassemblylinepopuppage.h
    display/page/popup/vtempdonotforgetphonepop.h
    display/page/popup/vvoicedialerror.h
    display/page/popup/vvoicedialnotsupported.h
    display/page/system_setup/vsystemsafecodeinputpage.h
    display/page/system_setup/vsystemmedia_error_popuppage.h
    display/page/system_setup/vsystemmedialoadingpopuppage.h
    display/page/system_setup/vsystemmedianoaudiofilespopuppage.h
    display/page/system_setup/vsystempopup_alert_system_battery_low_shutdownpage.h
    display/page/system_setup/vsystempopup_confirm_system_battery_low_shutdown.h
    display/page/system_setup/vsystempopup_alert_system_temperature_warning.h
    display/page/system_setup/vsystempopup_alert_system_temperature_warning_display.h
    display/page/system_setup/vsystempopup_confirm_system_temperature_warning_cd.h
    display/page/system_setup/vsystempopup_alert_system_climate_error.h
    display/page/system_setup/vsystempopup_alert_system_ops_errorpage.h
    display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_1.h
    display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_2.h
    display/page/tuner/vtunerautostore.h
    display/page/tuner/vtunerdeletepreset.h
    display/page/tuner/vtunermainpage.h
    display/page/tuner/vtunersetup.h
    display/page/tuner/vtunerstationlist.h
    display/page/tuner/vtunerstationupdate.h
    display/page/tuner/vtunerstorepreset.h
    display/vdisplaytask.h)

add_executable(hmi
    main.cpp
    service/utility/vbasetask.cpp
    service/utility/vbaseproxy.cpp
    service/vmf/vmf_frame.cpp
    service/vmf/VmfThread.cpp
    control_logic/subsystem/proxy_decoders.cpp
    control_logic/subsystem/phase3_stubs.cpp
    control_logic/subsystem/power/vpowerproxy.cpp
    control_logic/subsystem/display/vdisplayproxy.cpp
    control_logic/subsystem/display/pop_page_table.cpp
    control_logic/subsystem/appconnect/vappconnectproxy.cpp
    control_logic/subsystem/audio/vaudioproxy.cpp
    control_logic/subsystem/audio/audio_queue.cpp
    control_logic/subsystem/audio/audio_channels.cpp
    control_logic/subsystem/bt/bt_browse.cpp
    control_logic/subsystem/bt/bt_state.cpp
    control_logic/subsystem/bt/vbtproxy.cpp
    control_logic/subsystem/bap/vbapproxy.cpp
    control_logic/subsystem/amfm/amfm_cmd.cpp
    control_logic/subsystem/media/media_cmd.cpp
    control_logic/subsystem/media/media_proxy_state.cpp
    display/cache/vmediabrowsecache.cpp
    display/page/media/media_format.cpp
    display/page/media/vmedia_main_overview.cpp
    display/page/media/vmediabrwpage.cpp
    display/controls/controlparts/vmediabrwlistbtnctrl.cpp
    display/controls/controlparts/vplaylistbuttonctrl.cpp
    display/controls/controlparts/vstateiconchangbuttonctr.cpp
    display/controls/controlparts/vpopuploading.cpp
    display/page/media/vmedia_bt_setup_device_selection.cpp
    display/page/media/vmedia_setup.cpp
    display/page/phone/vphonedata.cpp
    display/page/phone/vphonemainpage.cpp
    display/page/sound/vsoundsetupdata.cpp
    display/page/system_setup/vsystemsetupmainpage.cpp
    display/page/system_setup/vsystemsetup_languageselectpage.cpp
    display/page/system_setup/vsystemsetup_AddSpellerLanpage.cpp
    display/page/system_setup/vsystemsetup_screensetuppage.cpp
    display/page/system_setup/vsystemsetup_factorysetuppage.cpp
    display/page/system_setup/vsystemsetup_systeminforpage.cpp
    display/page/system_setup/vsystemsetup_unitspage.cpp
    display/page/system_time_calendar/vsystemsetup_time_date_settings.cpp
    display/page/system_time_calendar/vsystem_timeadjust.cpp
    display/page/system_time_calendar/vsystem_dateadjust.cpp
    display/page/system_setup/vsystemsetup_internalversioninforpage.cpp
    display/page/system_setup/vsystemsetup_copyrightspage.cpp
    display/page/car/vcar_climate.cpp
    display/page/car/vcar_driveassistant.cpp
    display/page/car/vcar_fsg_operate.cpp
    display/page/car/vcar_entry_main.cpp
    display/page/car/vcar_factorysetuppage.cpp
    display/page/car/vcar_individual_profile_setup.cpp
    display/page/car/vcarlightsetuppage.cpp
    display/page/car/vcar_mfa.cpp
    display/page/car/vcar_openclose.cpp
    display/page/car/vcar_ops.cpp
    display/page/car/vcarpdcsetup.cpp
    display/page/car/vcarpersonaleditcopy.cpp
    display/page/car/vcarpersonaleditmain.cpp
    display/page/car/vcarpersonalmain.cpp
    display/page/car/vcarpersonaltextspeller.cpp
    display/page/car/vcar_seat_setting.cpp
    display/page/car/vcar_service_interval.cpp
    display/page/car/vcar_sight.cpp
    display/page/car/vcar_tires.cpp
    display/page/car/vcarsetupdata.cpp
    display/page/car/vcarsetuppage.cpp
    display/page/car/vcarstartstop.cpp
    display/page/climate/vclimate_pureair.cpp
    display/page/climate/vClimate_main.cpp
    display/page/climate/vClimate_setup.cpp
    display/page/climate/vClimate_parkheater.cpp
    display/page/climate/vClimate_timer_adjustment.cpp
    display/page/climate/vClimate_timer_config.cpp
    display/page/climate/vClimate_timer_range.cpp
    display/page/climate/vClimate_seatheater_popup.cpp
    display/page/sound/vsoundsetupmain.cpp
    display/page/sound/vtonesetuptmb.cpp
    display/page/sound/vtonesetupfaderbalance.cpp
    display/page/sound/vsoundvolumesetup.cpp
    display/page/sound/vsoundnormalvolumepopuppage.cpp
    display/page/phone/vphonemaindialpage.cpp
    display/page/phone/vphonecontactpage.cpp
    display/page/phone/vphonecallstackpage.cpp
    display/page/phone_setup/vphonesetuppage.cpp
    display/page/phone_setup/vphonesetupprofilepage.cpp
    display/page/phone_setup/veditfavoritepage.cpp
    display/page/phone_setup/vprofiledeletepage.cpp
    display/page/phone_setup/vphonesetupinternalringtonepage.cpp
    display/page/keypad/vkeypad_textspellersetup.cpp
    display/page/phone_setup/vphonesetupbluetoothsetupmainpage.cpp
    display/page/phone/vbtsearchresultpage.cpp
    display/page/phone/vphonecontactupdatepage.cpp
    display/page/phone/vphonecallstackupdatepage.cpp
    display/page/phone/vbtprofileselectionpage.cpp
    display/page/phone_setup/vpaireddevicespage.cpp
    display/page/phone/vphonesetupselection.cpp
    display/page/popup/vincomingcallpop.cpp
    display/page/popup/vphonecallextpop.cpp
    display/page/popup/vphonedialfailedpop.cpp
    display/page/popup/valertingphonenolinepop.cpp
    display/page/popup/vphonefavoritedelpop.cpp
    display/page/popup/vphonefavoritedelallpop.cpp
    display/page/popup/vphoneprofiledelpop.cpp
    display/page/popup/vphoneprofiledelallpop.cpp
    display/page/popup/vinfobatterywarningpop.cpp
    display/page/popup/vinfocontactavailablepop.cpp
    display/page/popup/vinfocontactincompletepop.cpp
    display/page/popup/vinfoservconnlostpop.cpp
    display/page/popup/vinfophoneuserconnectpop.cpp
    display/page/popup/vtempdonotforgetphonepop.cpp
    display/page/popup/vvoicedialerror.cpp
    display/page/popup/vvoicedialnotsupported.cpp
    display/page/popup/vphonenotinstalledpop.cpp
    display/page/popup/vsafecodeincorrectpopuppage.cpp
    display/page/popup/vsafecodelockedpopuppage.cpp
    display/page/popup/vsafecodeunlockassemblylinepopuppage.cpp
    display/page/system_setup/vsystemsafecodeinputpage.cpp
    display/page/popup/vphoneactivecallhandoverpop.cpp
    display/page/popup/vconfirmbtunableconnecta2dp.cpp
    display/page/popup/vbtswdlerrorpop.cpp
    display/page/popup/valerta2dpnotenabledpop.cpp
    display/page/popup/valertbondinggeneralerrorpop.cpp
    display/page/popup/valertbondingserviceerrorpop.cpp
    display/page/popup/valertbtbondingcardrivepop.cpp
    display/page/popup/valertbtconnectuserabortpop.cpp
    display/page/popup/valertconngeneralerrpop.cpp
    display/page/popup/valertdenyrolechangepop.cpp
    display/page/popup/valertpairdelallfailedpop.cpp
    display/page/popup/valertpairgeneralerrorpop.cpp
    display/page/popup/valertpairingdeletingfailedpop.cpp
    display/page/popup/valertpairpkerrpop.cpp
    display/page/popup/valertpairtimeoutpop.cpp
    display/page/popup/valertprofiledisconnpo.cpp
    display/page/popup/vbtbondingssppop.cpp
    display/page/popup/vbtbondingsuccesspop.cpp
    display/page/popup/vbtbondinguserabort.cpp
    display/page/popup/vbtconnuserabortpop.cpp
    display/page/popup/vbtdisablea2dppop.cpp
    display/page/popup/vbtdisableenginepop.cpp
    display/page/popup/vbtenablea2dppop.cpp
    display/page/popup/vbtenginenotdisabledpop.cpp
    display/page/popup/vbtenginenotenabledpop.cpp
    display/page/popup/vbtextreqpop.cpp
    display/page/popup/vbthelppop.cpp
    display/page/popup/vbtintreqoverwritepop.cpp
    display/page/popup/vbtprofilenotavailablepop.cpp
    display/page/popup/vbtscontacterrorpop.cpp
    display/page/popup/vconfirmbtswdlinprogress.cpp
    display/page/popup/vconfirmcontactfailurepop.cpp
    display/page/popup/vconfirmprofiledisconnpop.cpp
    display/page/popup/vdelallpairingdevicespop.cpp
    display/page/popup/vdelpairingdevicepop.cpp
    display/page/popup/vprogressbtbondingpkverifypop.cpp
    display/page/popup/vprogressbtestbondpop.cpp
    display/page/popup/vprogressbtestconnpop.cpp
    display/page/popup/vprogressbtservreqpop.cpp
    display/page/popup/vprogresspkreqpop.cpp
    display/page/popup/vprogresssspenterpop.cpp
    display/page/popup/vprogresswaitingpop.cpp
    display/page/popup/vinfoscontacterrgeneralpop.cpp
    display/page/popup/vconfirmprofileunableconnectpop.cpp
    display/page/popup/vconfirmpersonalcommonpop.cpp
    display/page/popup/vcar_fpa.cpp
    display/page/popup/vcarconfirmpersonalsafetypop.cpp
    display/page/popup/vcarfpasettingsreset.cpp
    display/page/popup/vcarsetuppersonalkeyassign.cpp
    display/page/popup/vcarsetuppersonaloperationpop.cpp
    display/page/popup/vcartirecalcresult.cpp
    display/page/popup/vcartiretpmsconfirm.cpp
    display/page/popup/vclimatefunctionfailure.cpp
    display/page/popup/vclimatesetupnotavailable.cpp
    display/page/popup/vconfirmcarsetuppersonaloff.cpp
    display/page/popup/vinfofpaavailable.cpp
    display/page/popup/vprogresspersonalkeyassignwaitpop.cpp
    display/page/popup/vprogresspersonalwaitpop.cpp
    display/page/phone/vphonevoicedialpage.cpp
    display/page/media/media_popup_text.cpp
    display/page/media/vmedia_btactivecall_pop.cpp
    display/page/media/vpopup_com.cpp
    display/page/popup/vconfirmmediarcperrornofiles.cpp
    display/page/popup/vconfirmmixrepeatsubfolder.cpp
    display/page/system_setup/vsystemmedia_error_popuppage.cpp
    display/page/system_setup/vsystemmedialoadingpopuppage.cpp
    display/page/system_setup/vsystemmedianoaudiofilespopuppage.cpp
    display/page/system_setup/vsystempopup_alert_system_battery_low_shutdownpage.cpp
    display/page/system_setup/vsystempopup_confirm_system_battery_low_shutdown.cpp
    display/page/system_setup/vsystempopup_alert_system_temperature_warning.cpp
    display/page/system_setup/vsystempopup_alert_system_temperature_warning_display.cpp
    display/page/system_setup/vsystempopup_confirm_system_temperature_warning_cd.cpp
    display/page/system_setup/vsystempopup_alert_system_climate_error.cpp
    display/page/system_setup/vsystempopup_alert_system_ops_errorpage.cpp
    display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_1.cpp
    display/page/system_setup/vsystempopup_alert_system_speller_disclaimer_2.cpp
    control_logic/subsystem/amfm/vamfmproxy.cpp
    control_logic/subsystem/media/vmediaproxy.cpp
    control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.cpp
    control_logic/subsystem/pss/vpssproxy.cpp
    control_logic/subsystem/pss/vpssretrytimer.cpp
    control_logic/subsystem/diag/vdiagproxy.cpp
    control_logic/subsystem/service/vserviceproxy.cpp
    control_logic/mode/vbasefilter.cpp
    control_logic/mode/amfm_filter_msg.cpp
    control_logic/mode/vprehandlefilter.cpp
    control_logic/mode/audio/vaudionotifyfilter.cpp
    control_logic/mode/audio/vaudiocmdfilter.cpp
    control_logic/mode/camera/vcameranotifyfilter.cpp
    control_logic/mode/display/vdisplaycmdfilter.cpp
    control_logic/mode/amfm/vamfmnotifyfilter.cpp
    control_logic/mode/amfm/vamfmcmdfilter.cpp
    control_logic/mode/ipcl/vhmikey.cpp
    control_logic/mode/ipcl/vipclnotifyfilter.cpp
    control_logic/mode/media/vmedianotifyfilter.cpp
    control_logic/mode/media/vmediacmdfilter.cpp
    control_logic/mode/power/vpowernotifyfilter.cpp
    control_logic/vcontroltask.cpp
    control_logic/input/input_decoders.cpp
    control_logic/input/vkeydriver.cpp
    control_logic/input/vknobdriver.cpp
    display/multitouch/vmultitouch.cpp
    display/base/control_layout.cpp
    display/base/controlcreator.cpp
    display/controls/controlbase/vmoveablebase.cpp
    display/controls/controlbase/vvisibilitybase.cpp
    display/controls/controlbase/vdynamicbase.cpp
    display/controls/controlbase/itembase.cpp
    display/controls/controlbase/complexcontrol.cpp
    display/controls/controlbase/buttonbase.cpp
    display/controls/controlbase/igdtbuttonbase.cpp
    display/controls/controlbase/vcursorlogic.cpp
    display/controls/controlbase/listcommon.cpp
    display/controls/controlbase/listbase.cpp
    display/controls/controlbase/sliderengine_core.cpp
    display/controls/controlbase/sliderengine.cpp
    display/controls/controlbase/listelem.cpp
    display/controls/list_math.cpp
    display/controls/controlparts/igdtimageitem.cpp
    display/controls/controlparts/igdttextitem.cpp
    display/controls/controlparts/compositeitem.cpp
    display/controls/controlparts/compositebackground.cpp
    display/controls/controlparts/igdtbutton.cpp
    display/controls/controlparts/slider.cpp
    display/controls/controlparts/vexpandbuttonctrl.cpp
    display/controls/controlparts/vigdtexpandsliderctrl.cpp
    display/controls/controlparts/vigdtlistexpandsliderctrl.cpp
    display/controls/controlparts/dynamiclist.cpp
    display/controls/controlparts/staticlist.cpp
    display/controls/controlparts/vcompositetextctrl.cpp
    display/controls/controlparts/vdynamicbutton.cpp
    display/controls/controlparts/vdropdownctrl.cpp
    display/controls/controlparts/vdynamicitem.cpp
    display/controls/controlparts/vloadingctrl.cpp
    display/controls/controlparts/vmediabrwlistbtnctrl.cpp
    display/controls/controlparts/vplaylistbuttonctrl.cpp
    display/controls/controlparts/vstateiconchangbuttonctr.cpp
    display/controls/controlparts/vpopuploading.cpp
    display/controls/controlparts/vmultitextctrl.cpp
    display/controls/controlparts/velasticctrl.cpp
    display/controls/controlparts/vmoveableitem.cpp
    display/controls/controlparts/vswitcherctrl.cpp
    display/controls/controlparts/vtunerpresetsbar.cpp
    display/controls/controlparts/vlpushupctrl.cpp
    display/controls/controlparts/vstationlistbtnctrl.cpp
    display/controls/controlparts/vselectbuttonctrl.cpp
    display/controls/controlparts/vfpabtnctrl.cpp
    display/controls/controlparts/vcallinteractivectrl.cpp
    display/controls/controlparts/vcallstacklistbuttonctrl.cpp
    display/controls/controlparts/veditfavoritebuttonctrl.cpp
    display/controls/controlparts/vigdteditfieldctrl.cpp
    display/controls/controlparts/vkeypadctrl.cpp
    display/controls/controlparts/vpaireddevicebuttonctrl.cpp
    display/controls/controlparts/vphonecontactlistbuttonctrl.cpp
    display/controls/controlparts/vphonecontactlistctrl.cpp
    display/controls/controlparts/vsearchresultbuttonctrl.cpp
    display/controls/controlparts/vwidthvariablebuttonctrl.cpp
    display/controls/controlparts/vwithassociatectrl.cpp
    display/controls/controlparts/scrollbarcontrol.cpp
    display/controls/controlparts/vmainpagestatusline.cpp
    display/page/base/basepage.cpp
    display/page/base/pagemanager.cpp
    display/page/base/vpopupmanager.cpp
    display/page/appconnect/vappnoconnection.cpp
    display/page/appconnect/vappconnectinfo.cpp
    display/page/tuner/vtunerautostore.cpp
    display/page/tuner/vtunerdeletepreset.cpp
    display/page/tuner/vtunermainpage.cpp
    display/page/tuner/vtunersetup.cpp
    display/page/tuner/vtunerstationlist.cpp
    display/page/tuner/vtunerstationupdate.cpp
    display/page/tuner/vtunerstorepreset.cpp
    display/page/tuner/vtunerdata.cpp
    display/page/tuner/tuner_band_flag.cpp
    display/page/etm/vetmdata.cpp
    display/page/etm/vetmmain.cpp
    display/page/etm/vetmversionmain.cpp
    display/page/etm/vetmversionhmi.cpp
    display/page/etm/vetmsoftware.cpp
    display/page/etm/vetmaudiofw.cpp
    display/page/etm/vetmaudiomanage.cpp
    display/page/etm/vetmaudiovolume.cpp
    display/page/etm/vetmsoundsetting.cpp
    display/page/etm/vetmradiomonitor.cpp
    display/page/etm/vetmtunermonitor.cpp
    display/page/etm/vetmtunerspeller.cpp
    display/page/etm/vetmtunersetupmain.cpp
    display/page/etm/vetmtunerspecialsetup.cpp
    display/page/etm/vetmadjustvalue.cpp
    display/page/etm/vetmtunertimerinfo.cpp
    display/page/etm/vetmhardwaremain.cpp
    display/page/etm/vetmhwmicrophone.cpp
    display/page/etm/vetmhwpartspage.cpp
    display/page/etm/vetmhmilookfeelpage.cpp
    display/page/etm/vetmhmipicviewerpage.cpp
    display/page/etm/vetmtouchscreentest.cpp
    display/page/etm/vetmdrivelevelspeller.cpp
    display/page/etm/vetmpowermanage.cpp
    display/page/etm/vetmpowerspeller.cpp
    display/page/etm/vetmbtdeviceinfo.cpp
    display/page/etm/vetmbtdevicespage.cpp
    display/page/etm/vetmbterrorlogpage.cpp
    display/page/etm/vetmcardiagmainpage.cpp
    display/page/etm/vetmcarmucodepage.cpp
    display/page/etm/vetmmediafileinfo.cpp
    display/page/etm/vetmmediamonitor.cpp
    display/page/etm/vetmswbtmainpage.cpp
    display/page/etm/vetmswcarmainpage.cpp
    display/page/etm/vetmswtelmainpage.cpp
    display/page/etm/vetmandroidautomain.cpp
    display/page/etm/vetmcarplay.cpp
    display/page/etm/vetmdevicespreferencestatus.cpp
    display/page/etm/vetmirrorlinkmain.cpp
    display/page/service/vservice_data.cpp
    display/page/service/vservice_fmam_monitors_main.cpp
    display/page/service/vservice_mode_fmam_selectrelease_main.cpp
    display/page/service/vservice_swdl_allshow.cpp
    display/page/service/vservice_swdl_download_progress.cpp
    display/page/service/vservice_swdl_main.cpp
    display/page/service/vservice_swdl_reboot.cpp
    display/page/diag/vdiag_displaytest.cpp
    display/page/diag/vdiag_mqb_displaytest.cpp
    display/page/eol_test/veol_test.cpp
    display/page/eol_test/veol_touch_panel_test.cpp
    display/page/tuner/tuner_format.cpp
    display/display_msg.cpp
    display/vdisplaytask.cpp
    ${HMI_MOC_SOURCES}
    display/igdt/igdt_strings.cpp
    display/igdt/igdt_ovg.cpp
    display/igdt/igdt_gl.cpp
    display/igdt/igdt_keyfocus.cpp
    display/igdt/igdt_runtime.cpp
    display/igdt/igdt_scene.cpp
    display/igdt/igdt_text.cpp
    display/igdt/igdt_textbuf.cpp
    display/igdt/igdt_touch.cpp
    display/igdt/extend/igdt_wrapper.cpp
    display/igdt/extend/text_glow.cpp
    display/igdt/extend/ui_auto_add_line.cpp
    "${RCD330_GEN_DIR}/igdt_tables_vw.cpp"
    "${RCD330_GEN_DIR}/strings_vw.cpp")
target_include_directories(hmi PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(hmi PRIVATE rcd330_qtcore rcd330_osal rcd330_GAL rcd330_EGL rcd330_GLESv2
    rcd330_freetype rcd330_vmf_client rcd330_ts pthread)
target_compile_options(hmi PRIVATE -Wall -Wextra)
