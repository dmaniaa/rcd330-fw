// Stock source: display/controls/controlparts/vcallinteractivectrl.cpp
#include "display/controls/controlparts/vcallinteractivectrl.h"

#include "display/controls/controlparts/igdtimageitem.h"
#include "display/controls/controlparts/igdttextitem.h"
#include "display/controls/controlparts/vdynamicitem.h"
#include "display/controls/controlparts/vloadingctrl.h"

namespace STDPlusLogicalControlLibrary {

namespace {

const uint32_t kStrUnknown = 0x10097;
const uint32_t kStrHeld = 0xff60;
const uint32_t kFailStrings[7] = {0xfe3f, 0xfec7, 0xfee4, 0x10040, 0x1013c, 0xfdf6, 0xfe30};

QString FormatPersonName(const QString& first, const QString& last, const QString& fallback, int sort_type) {
    if (first.isEmpty() && last.isEmpty()) return fallback;
    if (first.isEmpty()) return last;
    if (last.isEmpty()) return first;
    return sort_type == 0 ? (last + " " + first) : (first + " " + last);
}

} // namespace

// 0x00335ad4 VCallInterActiveCtrl::VCallInterActiveCtrl
VCallInterActiveCtrl::VCallInterActiveCtrl(const TextItemContainer call_names[2], const ImageItemContainer& num_types,
                                           const DynamicItemContainer& dur_infos, const TextItemContainer& dur_times,
                                           const LoadingCtrlContainer& con_anims, const ButtonContainer buttons[2],
                                           const DynamicItemContainer& dy_btn_nums, VDynamicItem* container)
    : ComplexControl(0, 0, 800, 480, ItemContainer(), 0, 0),
      m_num_type(num_types),
      m_dur_info(dur_infos),
      m_dur_time(dur_times),
      m_con_anim(con_anims),
      m_dy_btn_num(dy_btn_nums),
      m_container(container),
      m_status(kStatusHidden) {
    for (int i = 0; i < 2; ++i) {
        m_call_name[i] = call_names[i];
        m_btns[i] = buttons[i];
        for (size_t j = 0; j < m_call_name[i].size(); ++j) {
            if (m_call_name[i][j]) {
                AddChild(m_call_name[i][j]);
                if (i == 1) m_call_name[i][j]->SetWidthDelta(-45);
            }
        }
        for (size_t j = 0; j < m_btns[i].size(); ++j) {
            if (m_btns[i][j]) AddChild(m_btns[i][j]);
        }
    }
    for (size_t i = 0; i < m_num_type.size(); ++i) {
        if (m_num_type[i]) AddChild(m_num_type[i]);
    }
    for (size_t i = 0; i < m_dur_info.size(); ++i) {
        if (m_dur_info[i]) AddChild(m_dur_info[i]);
    }
    for (size_t i = 0; i < m_dur_time.size(); ++i) {
        if (m_dur_time[i]) AddChild(m_dur_time[i]);
    }
    for (size_t i = 0; i < m_con_anim.size(); ++i) {
        if (m_con_anim[i]) AddChild(m_con_anim[i]);
    }
    for (size_t i = 0; i < m_dy_btn_num.size(); ++i) {
        if (m_dy_btn_num[i]) AddChild(m_dy_btn_num[i]);
    }
    if (m_container) {
        AddChild(m_container);
        m_container->SetDynIndex(0);
    }
}

// 0x0033645c VCallInterActiveCtrl::~VCallInterActiveCtrl
VCallInterActiveCtrl::~VCallInterActiveCtrl() {}

// 0x0033515c VCallInterActiveCtrl::SetInterActiveStatus
void VCallInterActiveCtrl::SetInterActiveStatus(int status) {
    if (status == kStatusHidden) {
        for (size_t i = 0; i < m_con_anim.size(); ++i) {
            if (m_con_anim[i]) m_con_anim[i]->SetActive(false);
        }
        m_status = kStatusHidden;
        return;
    }
    if (status == kStatusSingle || status == kStatusDual) {
        m_status = status;
        if (m_container) m_container->SetDynIndex(status);
    }
}

// 0x00331904 VCallInterActiveCtrl::SetBtnNum
void VCallInterActiveCtrl::SetBtnNum(int btn_num) {
    if (m_status < 0 || static_cast<size_t>(m_status) >= m_dy_btn_num.size()) return;
    if (m_dy_btn_num[m_status]) m_dy_btn_num[m_status]->SetDynIndex(btn_num);
}

// 0x00331808 VCallInterActiveCtrl::SetCallNumType
void VCallInterActiveCtrl::SetCallNumType(int num_type) {
    if (m_status < 0 || static_cast<size_t>(m_status) >= m_num_type.size()) return;
    if (!m_num_type[m_status]) return;
    if (num_type < 0) {
        m_num_type[m_status]->SetVisibility(false);
    } else {
        m_num_type[m_status]->SetVisibility(true);
        m_num_type[m_status]->SetDynIndex(num_type);
    }
}

// 0x0033510c VCallInterActiveCtrl::GetLoadVisibity
bool VCallInterActiveCtrl::GetLoadVisibity() const {
    if (m_status < 0 || static_cast<size_t>(m_status) >= m_con_anim.size()) return false;
    return m_con_anim[m_status] ? m_con_anim[m_status]->IsActive() : false;
}

// 0x0033279c VCallInterActiveCtrl::SetFailInfo
void VCallInterActiveCtrl::SetFailInfo(uint8_t reason) {
    if (m_status < 0 || m_status > 1) return;
    if (static_cast<size_t>(m_status) < m_dur_info.size() && m_dur_info[m_status]) {
        m_dur_info[m_status]->SetDynIndex(0);
    }
    if (static_cast<size_t>(m_status) < m_dur_time.size() && m_dur_time[m_status] && reason < 7) {
        m_dur_time[m_status]->SetText(kFailStrings[reason]);
    }
}

// 0x0033532c VCallInterActiveCtrl::SetDurationInfo
void VCallInterActiveCtrl::SetDurationInfo(int call_state, const char* dur_str) {
    if (m_status < 0 || m_status > 1) return;
    if (static_cast<size_t>(m_status) < m_con_anim.size() && m_con_anim[m_status]) {
        m_con_anim[m_status]->SetActive(false);
    }
    if (call_state == 1) {
        if (static_cast<size_t>(m_status) < m_dur_info.size() && m_dur_info[m_status]) {
            m_dur_info[m_status]->SetDynIndex(0);
        }
        if (static_cast<size_t>(m_status) < m_dur_time.size() && m_dur_time[m_status]) {
            m_dur_time[m_status]->SetText(dur_str ? dur_str : "", 1);
        }
    } else if (call_state == 2) {
        if (static_cast<size_t>(m_status) < m_dur_info.size() && m_dur_info[m_status]) {
            m_dur_info[m_status]->SetDynIndex(0);
        }
        if (static_cast<size_t>(m_status) < m_dur_time.size() && m_dur_time[m_status]) {
            m_dur_time[m_status]->SetText(kStrHeld);
        }
    } else if (call_state == 3 || call_state == 4) {
        if (static_cast<size_t>(m_status) < m_dur_info.size() && m_dur_info[m_status]) {
            m_dur_info[m_status]->SetDynIndex(1);
        }
        if (static_cast<size_t>(m_status) < m_con_anim.size() && m_con_anim[m_status]) {
            m_con_anim[m_status]->SetActive(true);
        }
    }
}

// 0x00332adc VCallInterActiveCtrl::SetText
void VCallInterActiveCtrl::SetText(const QString& first, const QString& last, const QString& fallback, int sort_type) {
    if (m_status < 0 || m_status > 1) return;
    const TextItemContainer& lines = m_call_name[m_status];
    if (lines.empty()) return;
    const QString full = FormatPersonName(first, last, fallback, sort_type);
    if (lines[0]) lines[0]->SetText(full, 0);
    if (lines.size() > 1 && lines[1]) lines[1]->SetText("", 0);
}

// 0x00334cb4 VCallInterActiveCtrl::SetCallName
void VCallInterActiveCtrl::SetCallName(int mode, const QString& num, const QString& first, const QString& last,
                                       const QString& fallback, int sort_type) {
    if (m_status < 0 || m_status > 1) return;
    const TextItemContainer& lines = m_call_name[m_status];
    if (mode == 0) {
        for (size_t i = 0; i < lines.size(); ++i) {
            if (lines[i]) lines[i]->SetText("", 0);
        }
        return;
    }
    if (!num.isEmpty() || !first.isEmpty() || !last.isEmpty() || !fallback.isEmpty()) {
        SetText(first, last, fallback.isEmpty() ? num : fallback, sort_type);
    } else {
        if (!lines.empty() && lines[0]) lines[0]->SetText(kStrUnknown);
        if (lines.size() > 1 && lines[1]) lines[1]->SetText("", 0);
    }
}

// 0x003313f0 VCallInterActiveCtrl::MakeConferenceCallName
void VCallInterActiveCtrl::MakeConferenceCallName(const QString& first, const QString& last, const QString& num,
                                                  int sort_type, uint32_t idx) {
    if (idx >= 5) return;
    m_conf_names[idx] = FormatPersonName(first, last, num, sort_type);
}

// 0x003320b0 VCallInterActiveCtrl::SetConfCallName1
void VCallInterActiveCtrl::SetConfCallName1(int mode, const QString& num, const QString& first, const QString& last,
                                            const QString& fallback, int sort_type, uint32_t idx) {
    if (m_status < 0 || m_status > 1) return;
    const TextItemContainer& lines = m_call_name[m_status];
    if (idx >= lines.size() || !lines[idx]) return;
    if (mode == 0) {
        lines[idx]->SetText("", 0);
        return;
    }
    const QString text = FormatPersonName(first, last, fallback.isEmpty() ? num : fallback, sort_type);
    if (text.isEmpty()) lines[idx]->SetText(kStrUnknown);
    else lines[idx]->SetText(text, 0);
}

// 0x00331a00 VCallInterActiveCtrl::SetConfCallName2
void VCallInterActiveCtrl::SetConfCallName2() {
    if (m_status < 0 || m_status > 1) return;
    const TextItemContainer& lines = m_call_name[m_status];
    if (lines.size() < 2 || !lines[1]) return;
    QString joined;
    for (int i = 0; i < 5; ++i) {
        if (m_conf_names[i].isEmpty()) continue;
        if (!joined.isEmpty()) joined += ",";
        joined += m_conf_names[i];
    }
    if (joined.isEmpty()) lines[1]->SetText(kStrUnknown);
    else lines[1]->SetText(joined, 0);
}

// 0x00331ce4 VCallInterActiveCtrl::SetSpecialConfCallName
void VCallInterActiveCtrl::SetSpecialConfCallName() {
    if (m_status < 0 || m_status > 1) return;
    const TextItemContainer& lines = m_call_name[m_status];
    if (lines.empty()) return;
    if (lines[0]) {
        if (m_conf_names[0].isEmpty()) lines[0]->SetText(kStrUnknown);
        else lines[0]->SetText(m_conf_names[0], 0);
    }
    if (lines.size() > 1 && lines[1]) {
        QString rest;
        for (int i = 1; i < 5; ++i) {
            if (m_conf_names[i].isEmpty()) continue;
            if (!rest.isEmpty()) rest += ",";
            rest += m_conf_names[i];
        }
        if (rest.isEmpty()) lines[1]->SetText("", 0);
        else lines[1]->SetText(rest, 0);
    }
}

} // namespace STDPlusLogicalControlLibrary
