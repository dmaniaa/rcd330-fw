// Stock source: control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.cpp
//
// Cluster / BAP clock and calendar for the status bar clock.
#include "control_logic/subsystem/system_time_calendar/calendar.h"
#ifndef RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_SYSTEM_TIME_CALENDAR_VSYSTEMTIMECALENDARPROXY_H
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_SYSTEM_TIME_CALENDAR_VSYSTEMTIMECALENDARPROXY_H

#include <stdint.h>
#include <QtCore/QMutex>

#include "service/utility/vbaseproxy.h"

class VSystemTimeCalendarProxy : public VBaseProxy {
public:
    static VSystemTimeCalendarProxy* Instance();

    void Init();
    void RestoreDate(const uint8_t* date);
    Calendar GetCalendar() const;
    void SendTimeValueToBap(const Calendar& c);
    void SendDateValueToBap(const Calendar& c);
    void SendTimeDateFormatToBap(const Calendar& c);
    void SetSummerTime(bool enabled);

    virtual void RecieveVmfMsg(uint8_t grp, uint8_t sub, const uint8_t* data, uint16_t len);

private:
    VSystemTimeCalendarProxy();

    mutable QMutex m_lock;
    Calendar m_calendar;
    bool m_have_time, m_have_date;
};

#endif // RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_SYSTEM_TIME_CALENDAR_VSYSTEMTIMECALENDARPROXY_H
