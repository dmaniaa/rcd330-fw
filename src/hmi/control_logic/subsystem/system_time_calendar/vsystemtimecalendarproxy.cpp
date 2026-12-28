// Stock source: control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.cpp
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"

#include "display/vdisplaytask.h"
#include <time.h>
#include "service/osal/osal_api.h"

namespace {

// 0x0096c79c kGroups
const uint8_t kGroups[1] = {0x70};

VSystemTimeCalendarProxy* g_systemTimeCalendarProxy = 0;

} // namespace

// 0x00202190 VSystemTimeCalendarProxy::VSystemTimeCalendarProxy
VSystemTimeCalendarProxy::VSystemTimeCalendarProxy() : m_have_time(false), m_have_date(false) {
    // Stock 0x001eef08 initializes time-format byte +8 to 0 (12-hour) until 0x70:0x0f arrives.
    const Calendar initial = {2014,6,13,0,0,0,true,false,1,1,1};
    m_calendar = initial;
}

// 0x002021d0 VSystemTimeCalendarProxy::Instance
VSystemTimeCalendarProxy* VSystemTimeCalendarProxy::Instance() {
    if (g_systemTimeCalendarProxy == 0) {
        g_systemTimeCalendarProxy = new VSystemTimeCalendarProxy();
    }
    return g_systemTimeCalendarProxy;
}

// 0x00202218 VSystemTimeCalendarProxy::Init
void VSystemTimeCalendarProxy::Init() {
    RegisterVmfGroup(kGroups, sizeof(kGroups));
}

// 0x0020241c VSystemTimeCalendarProxy::SetNewStartedTime
// DEVIATION: the power proxy supplies the three date bytes directly.
void VSystemTimeCalendarProxy::RestoreDate(const uint8_t* date) {
    if (!date || !Calendar::ValidDate(2000 + date[0], date[1], date[2])) return;
    QMutexLocker lock(&m_lock);
    if (m_have_date) return;
    m_calendar.year = 2000 + date[0];
    m_calendar.month = date[1];
    m_calendar.day = date[2];
    m_have_date = true;
}

// DEVIATION: use local time until each vehicle field group has arrived.
Calendar VSystemTimeCalendarProxy::GetCalendar() const {
    QMutexLocker lock(&m_lock);
    Calendar result = m_calendar;
    time_t now = time(0);
    tm local;
    if (localtime_r(&now, &local)) {
        if (!m_have_time) {
            result.hour = local.tm_hour;
            result.minute = local.tm_min;
        }
        if (!m_have_date && Calendar::ValidDate(local.tm_year+1900, local.tm_mon+1, local.tm_mday)) {
            result.year = local.tm_year+1900;
            result.month = local.tm_mon+1;
            result.day = local.tm_mday;
        }
    }
    return result;
}

// 0x00201fa4 VSystemTimeCalendarProxy::RecieveVmfMsg
void VSystemTimeCalendarProxy::RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len) {
    QMutexLocker lock(&m_lock);
    if (grp != 0x70 || sub != 1 || !m_calendar.Receive(data, len)) return;
    if (data[0] == 13) m_have_date = true;
    if (data[0] == 14) m_have_time = true;
    lock.unlock();
    if (VDisplayTask* task = VDisplayTask::Instance()) task->PostCalendarMsg(data, len);
}

// 0x0020222c VSystemTimeCalendarProxy::SendTimeValueToBap
void VSystemTimeCalendarProxy::SendTimeValueToBap(const Calendar& c) {
    if (c.hour < 0 || c.hour >= 24 || c.minute < 0 || c.minute >= 60) return;
    QMutexLocker lock(&m_lock);
    const CalendarCommand cmd = TimeCommand(c);
    m_have_time = true;
    m_calendar.hour = c.hour;
    m_calendar.minute = c.minute;
    lock.unlock();
    SendVmfMsg(cmd.bytes, cmd.Size());
}

// 0x00202280 VSystemTimeCalendarProxy::SendDateValueToBap
void VSystemTimeCalendarProxy::SendDateValueToBap(const Calendar& c) {
    if (!Calendar::ValidDate(c.year, c.month, c.day)) return;
    QMutexLocker lock(&m_lock);
    const CalendarCommand cmd = DateCommand(c);
    m_have_date = true;
    m_calendar.year = c.year;
    m_calendar.month = c.month;
    m_calendar.day = c.day;
    lock.unlock();
    SendVmfMsg(cmd.bytes, cmd.Size());
}

void VSystemTimeCalendarProxy::SendTimeDateFormatToBap(const Calendar& c) {
    if (c.date_format < 0 || c.date_format > 2) return;
    QMutexLocker lock(&m_lock);
    m_calendar.date_format = c.date_format;
    m_calendar.twelve_hour = c.twelve_hour;
    const CalendarCommand cmd = FormatCommand(c);
    lock.unlock();
    SendVmfMsg(cmd.bytes, cmd.Size());
}

// 0x000b3628 VBAPProxy::OnSetBAPSummerTime
// DEVIATION: store the flag with the time and date.
void VSystemTimeCalendarProxy::SetSummerTime(bool enabled) {
    const uint8_t msg[] = {0x8f,0x24,0,2,0x35,(uint8_t)enabled};
    QMutexLocker lock(&m_lock);
    m_calendar.summer = enabled;
    lock.unlock();
    SendVmfMsg(msg, sizeof(msg));
}
