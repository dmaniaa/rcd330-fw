// Stock source: display/page/phone/vphonedata.cpp
#include "display/page/phone/vphonedata.h"

#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/power/vpowerproxy.h"

namespace {

VPhoneData* g_phoneData = 0;

} // namespace

uint32_t PhoneThemeTint() {
    if (VAppConnectProxy::Instance()->GetRegionMode() != 2) return 0xffe6be00u;
    return VPowerProxy::Instance()->GetPlatformType() == 1 ? 0xff309048u : 0xff1e5affu;
}

// 0x00200974 VPhoneData::VPhoneData
VPhoneData::VPhoneData()
    : m_popup_status(2),
      m_contact_scr_type(3),
      m_callstack_scr_type(2),
      m_multi_req_from_dial(false),
      m_unknown_num_flag(false),
      m_fav_edit_mode(false),
      m_fav_slot(0),
      m_selected_device_id(0),
      m_callstack_filter(4),
      m_speller_mode(1),
      m_speller_title_type(0) {}

// 0x002009bc VPhoneData::Instance
VPhoneData* VPhoneData::Instance() {
    if (!g_phoneData) g_phoneData = new VPhoneData();
    return g_phoneData;
}

// 0x00200730 VPhoneData::GetPhoneContactPageId
uint8_t VPhoneData::GetPhoneContactPageId() {
    const BtState state = VBTProxy::Instance()->GetState();
    if (!state.contacts.empty()) return 0x60;
    m_contact_scr_type = state.contacts_received ? 1 : 2;
    return 0x61;
}

// 0x002009f8 VPhoneData::GetPhoneCallstackPageId
uint8_t VPhoneData::GetPhoneCallstackPageId() {
    const BtState state = VBTProxy::Instance()->GetState();
    if (!state.recent.empty()) return 0x5e;
    m_callstack_scr_type = state.recent_received ? 0 : 1;
    return 0x5f;
}
