#pragma once
#include <stdint.h>

// VSystem_TC_Data. Display order is DD-MM-YYYY, YYYY-MM-DD, MM-DD-YYYY.
struct Calendar {
    int year, month, day, hour, minute;
    int date_format;
    bool twelve_hour, summer;
    // 0x001f4bb4: 0 hides the row, 1 shows a restriction, 2 permits editing.
    uint8_t time_state, date_state, format_state;

    int DisplayHour() const { return twelve_hour ? (hour + 11) % 12 + 1 : hour; }

    static int Days(int year, int month) {
        const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
        if (month < 1 || month > 12) return 0;
        return days[month-1] + (month == 2 && year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
    }
    static bool ValidDate(int y, int m, int d) {
        return y >= 2000 && y <= 2254 && d >= 1 && d <= Days(y, m);
    }

    // 0x001f2480 VSystem_DateAdjustPage::OnTimeSetButton
    void StepDate(int column, int delta) {
        if (column < 0 || column > 2 || date_format < 0 || date_format > 2 ||
            !ValidDate(year, month, day) || (delta != 1 && delta != -1)) return;
        const int order[][3] = {{0,1,2},{2,1,0},{1,0,2}};
        const int field = order[date_format][column];
        if (field == 0) {
            day += delta;
            if (day >= 1 && day <= Days(year, month)) return;
            if (day > 1) day = 1;
        }
        if (field != 2) {
            month += delta;
            if (month == 13) { month = 1; ++year; }
            if (month == 0) { month = 12; --year; }
        } else {
            year += delta;
        }
        if (year == 2255) year = 2000;
        if (year == 1999) year = 2254;
        if (!day) day = Days(year, month);
        if (day > Days(year,month)) day = Days(year,month);
    }

    // 0x001ef89c VSystem_TimeAdjustPage::OnTimeSetButton
    void StepTime(int column, int delta) {
        if (column < 0 || column > 2 || (delta != 1 && delta != -1)) return;
        if (column == 1) minute = (minute + delta + 60) % 60;
        else hour = (hour + (column == 0 ? delta : 12) + 24) % 24;
    }

    bool Receive(const uint8_t* data, unsigned len) {
        if (!data || len < 3) return false;
        switch (data[0]) {
        case 10:
            if (len < 4 || data[2] > 2) return false;
            if (data[1] == 0x48) format_state = data[2];
            else if (data[1] == 0x47) time_state = data[2];
            else if (data[1] == 0x45) date_state = data[2];
            else return false;
            break;
        case 13: {
            const int y = data[1] * 256 + data[2];
            if (len < 5 || !ValidDate(y, data[3], data[4])) return false;
            year = y; month = data[3]; day = data[4];
            break;
        }
        case 14:
            if (data[1] >= 24 || data[2] >= 60) return false;
            hour = data[1]; minute = data[2];
            break;
        case 15:
            if (data[1] > 2 || data[2] > 1) return false;
            date_format = data[1] ? 3 - data[1] : 0;
            twelve_hour = data[2] != 0;
            break;
        default: return false;
        }
        return true;
    }
};

struct CalendarCommand {
    uint8_t bytes[9];
    unsigned Size() const { return bytes[3] + 4; }
};

inline CalendarCommand TimeCommand(const Calendar& c) {
    CalendarCommand cmd = {{0x8f,0x24,0,3,10,(uint8_t)c.hour,(uint8_t)c.minute}};
    return cmd;
}
inline CalendarCommand DateCommand(const Calendar& c) {
    CalendarCommand cmd = {{0x8f,0x24,0,5,9,(uint8_t)(c.year >> 8),(uint8_t)c.year,(uint8_t)c.month,(uint8_t)c.day}};
    return cmd;
}
// Stock tail at 0x002023c8 (part of 0x001f4f08): VSystemTimeCalendarProxy::SendTimeDateFormatToBap
inline CalendarCommand FormatCommand(const Calendar& c) {
    CalendarCommand cmd = {{0x8f,0x24,0,3,0x48,(uint8_t)(c.date_format ? 3-c.date_format : 0),(uint8_t)c.twelve_hour}};
    return cmd;
}
