cmake_minimum_required(VERSION 3.20)

# Host-side unit tests (macOS/Linux compiler, not the zig ARM toolchain) for
# the portable parts of src/hmi: no Qt, GL or EGL. Run through
# `tools/build_hmi.sh --host-tests`.
#
# Adding a test: create test_<name>.cpp here and add one hmi_add_test() line
# below; list the portable sources it needs after the name.
project(rcd330_hmi_host_tests LANGUAGES CXX)
enable_testing()

set(HMI_SRC "${CMAKE_CURRENT_SOURCE_DIR}/..")

function(hmi_add_test name)
    add_executable(${name} ${name}.cpp ${ARGN})
    set_target_properties(${name} PROPERTIES CXX_STANDARD 98 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_include_directories(${name} PRIVATE "${HMI_SRC}")
    target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

hmi_add_test(test_igdt_strings "${HMI_SRC}/display/igdt/igdt_strings.cpp")

# Hard-key focus walk of the IGDT screen key handlers (0x0031c1d0 / 0x0031c5e0).
hmi_add_test(test_igdt_keyfocus "${HMI_SRC}/display/igdt/igdt_keyfocus.cpp")

# The gresfiles sweep needs the generated tex_table; only available after a
# full tools/build_hmi.sh run (RCD330_GEN_DIR), otherwise it is compiled out.
set(HMI_OVG_SOURCES "${HMI_SRC}/display/igdt/igdt_ovg.cpp")
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    list(APPEND HMI_OVG_SOURCES "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
endif()
hmi_add_test(test_igdt_ovg ${HMI_OVG_SOURCES})
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    target_compile_definitions(test_igdt_ovg PRIVATE HMI_HAVE_IGDT_TABLES)
endif()

hmi_add_test(test_igdt_textbuf "${HMI_SRC}/display/igdt/igdt_textbuf.cpp"
    "${HMI_SRC}/display/igdt/igdt_strings.cpp")

# Runtime checks need the generated scene tables, like test_igdt_ovg.
set(HMI_RUNTIME_SOURCES "${HMI_SRC}/display/igdt/igdt_runtime.cpp")
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    list(APPEND HMI_RUNTIME_SOURCES "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
endif()
hmi_add_test(test_igdt_runtime ${HMI_RUNTIME_SOURCES})
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    target_compile_definitions(test_igdt_runtime PRIVATE HMI_HAVE_IGDT_TABLES)
endif()

# Touch queue / hit test: the hit tests need the generated scene tables.
set(HMI_TOUCH_SOURCES "${HMI_SRC}/display/igdt/igdt_touch.cpp" "${HMI_SRC}/display/igdt/igdt_runtime.cpp")
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    list(APPEND HMI_TOUCH_SOURCES "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
endif()
hmi_add_test(test_igdt_touch ${HMI_TOUCH_SOURCES})
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    target_compile_definitions(test_igdt_touch PRIVATE HMI_HAVE_IGDT_TABLES)
endif()

# Text metrics (IGDT_MeasureText 0x00322304, glyph metrics 0x003224b0) and
# IGDT_SetGroupWidth over the stock fonts: needs the generated tables, the
# gresfiles (HMI_GRESFILES) and a host FreeType, so only with the real assets.
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    find_package(Freetype REQUIRED)
    hmi_add_test(test_igdt_text "${HMI_SRC}/display/igdt/igdt_text.cpp" "${HMI_SRC}/display/igdt/igdt_textbuf.cpp"
        "${HMI_SRC}/display/igdt/igdt_strings.cpp" "${HMI_SRC}/display/igdt/igdt_runtime.cpp"
        "${RCD330_GEN_DIR}/igdt_tables_vw.cpp" "${RCD330_GEN_DIR}/strings_vw.cpp")
    target_compile_definitions(test_igdt_text PRIVATE HMI_HAVE_IGDT_TABLES)
    target_link_libraries(test_igdt_text PRIVATE Freetype::Freetype)
endif()

# VMF framing (VBaseProxy::PackMsg 0x0005fe68) and listener routing (VmfThread).
hmi_add_test(test_vmf_core "${HMI_SRC}/service/vmf/vmf_frame.cpp")

# Subsystem proxy VMF payload decoders, display page tables and the media
# popup texts / key sets.
hmi_add_test(test_audio_queue "${HMI_SRC}/control_logic/subsystem/audio/audio_queue.cpp")

hmi_add_test(test_time)
hmi_add_test(test_proxies "${HMI_SRC}/control_logic/subsystem/proxy_decoders.cpp"
    "${HMI_SRC}/control_logic/subsystem/amfm/amfm_cmd.cpp"
    "${HMI_SRC}/control_logic/subsystem/media/media_proxy_state.cpp"
    "${HMI_SRC}/control_logic/subsystem/display/pop_page_table.cpp"
    "${HMI_SRC}/display/page/media/media_popup_text.cpp")

# Notify filter chain (control_logic/mode) against a mock IFilterActions.
set(HMI_MODE "${HMI_SRC}/control_logic/mode")
hmi_add_test(test_filters "${HMI_MODE}/vbasefilter.cpp" "${HMI_MODE}/amfm_filter_msg.cpp" "${HMI_MODE}/vprehandlefilter.cpp"
    "${HMI_SRC}/control_logic/subsystem/proxy_decoders.cpp"
    "${HMI_MODE}/amfm/vamfmnotifyfilter.cpp"
    "${HMI_MODE}/ipcl/vhmikey.cpp" "${HMI_MODE}/ipcl/vipclnotifyfilter.cpp"
    "${HMI_MODE}/power/vpowernotifyfilter.cpp" "${HMI_MODE}/display/vdisplaycmdfilter.cpp"
    "${HMI_MODE}/camera/vcameranotifyfilter.cpp"
    "${HMI_MODE}/media/vmedianotifyfilter.cpp" "${HMI_MODE}/audio/vaudiocmdfilter.cpp"
    "${HMI_SRC}/control_logic/subsystem/media/media_proxy_state.cpp"
    "${HMI_SRC}/control_logic/subsystem/display/pop_page_table.cpp")
target_compile_definitions(test_filters PRIVATE HMI_HOST_TEST)

# Input driver decoders (VKeyDriver / VKnobDriver / VMultiTouch).
hmi_add_test(test_input_drivers "${HMI_SRC}/control_logic/input/input_decoders.cpp")

# Control library layout (display/base/control_layout): node lookup, rects,
# composite sizing, the button touch state machine and the list maths. The scene-table
# checks need the generated tables, like test_igdt_touch.
set(HMI_CONTROLS_SOURCES "${HMI_SRC}/display/base/control_layout.cpp" "${HMI_SRC}/display/igdt/igdt_runtime.cpp"
    "${HMI_SRC}/display/controls/list_math.cpp" "${HMI_SRC}/display/controls/controlbase/sliderengine_core.cpp"
    "${HMI_SRC}/display/igdt/extend/ui_auto_add_line.cpp" "${HMI_SRC}/display/igdt/extend/text_glow.cpp")
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    list(APPEND HMI_CONTROLS_SOURCES "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
endif()
hmi_add_test(test_controls ${HMI_CONTROLS_SOURCES})
target_compile_definitions(test_controls PRIVATE HMI_HOST_TEST)
if(RCD330_GEN_DIR AND EXISTS "${RCD330_GEN_DIR}/igdt_tables_vw.cpp")
    target_compile_definitions(test_controls PRIVATE HMI_HAVE_IGDT_TABLES)
endif()

# AM/FM tuner command byte table (pinned to the stock VAMFMProxy senders).
hmi_add_test(test_amfm_cmd "${HMI_SRC}/control_logic/subsystem/amfm/amfm_cmd.cpp")
hmi_add_test(test_bt_browse "${HMI_SRC}/control_logic/subsystem/bt/bt_browse.cpp"
    "${HMI_SRC}/control_logic/subsystem/bt/bt_state.cpp")
hmi_add_test(test_bt_state "${HMI_SRC}/control_logic/subsystem/bt/bt_state.cpp"
    "${HMI_SRC}/display/page/base/vpopupmanager.cpp"
    "${HMI_SRC}/control_logic/subsystem/display/pop_page_table.cpp"
    "${HMI_SRC}/control_logic/subsystem/proxy_decoders.cpp")
target_compile_definitions(test_bt_state PRIVATE HMI_HOST_TEST)
hmi_add_test(test_media_cmd "${HMI_SRC}/control_logic/subsystem/media/media_cmd.cpp")
hmi_add_test(test_media_cache "${HMI_SRC}/display/cache/vmediabrowsecache.cpp" "${HMI_SRC}/display/page/media/media_format.cpp"
    "${HMI_SRC}/control_logic/subsystem/proxy_decoders.cpp")

# Tuner data store and the tuner page frequency / preset / PS text.
hmi_add_test(test_tuner_data "${HMI_SRC}/display/page/tuner/vtunerdata.cpp"
    "${HMI_SRC}/display/page/tuner/tuner_format.cpp")

# Tuner page band-changing flag across page replacement (impl +0x14f).
hmi_add_test(test_tuner_band_flag "${HMI_SRC}/display/page/tuner/tuner_band_flag.cpp")

# DISPLAY_MSG packing (VDisplayTask::PostSubsystemMsg 0x00063bd8).
hmi_add_test(test_display_msg "${HMI_SRC}/display/display_msg.cpp")
