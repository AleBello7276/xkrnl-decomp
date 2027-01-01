#include "time.h"

#include <krnl.h>

#define EPOCH_YEAR 1601
#define MILLISECONDS_PER_DAY 86400000
#define TICKS_PER_MILLISECOND 10000

#define IsLeapYear(y) ((y) % 400 == 0 ? TRUE : (y) % 100 != 0 && (y) % 4 == 0)
#define DaysInYears(y) ((y) * 365 + (y) / 4 - (y) / 100 + (y) / 400)
#define DaysInMonth(table, month) ((table)[(month) + 1] - (table)[month])

// Each month table ends with the length of the year and a trailing zero.
const SHORT LeapYearDaysPrecedingMonth[14] = {0, 31, 60, 91, 121, 152, 182, 213, 244, 274, 305, 335, 366};
const SHORT NormalYearDaysPrecedingMonth[14] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};

ULONG RtlpElapsedDaysToYears(ULONG Days) {
    ULONG cycles = Days / 146097;
    ULONG centuries, fourYearPeriods;

    // A Gregorian cycle spans 400 years. The fractional-day corrections
    // keep a closing leap day in the last year of its period.
    Days -= cycles * 146097;
    centuries = (Days * 100 + 75) / 3652425;
    Days -= centuries * 36524;
    fourYearPeriods = Days / 1461;
    Days -= fourYearPeriods * 1461;

    return ((cycles * 4 + centuries) * 25 + fourYearPeriods) * 4 + (Days * 100 + 75) / 36525;
}

void RtlTimeToTimeFields(PLARGE_INTEGER Time, PTIME_FIELDS TimeFields) {
    LONGLONG totalMilliseconds = Time->QuadPart / TICKS_PER_MILLISECOND;
    ULONG days = (ULONG)(totalMilliseconds / MILLISECONDS_PER_DAY);
    ULONG milliseconds = (ULONG)totalMilliseconds - days * MILLISECONDS_PER_DAY;
    ULONG years, month, seconds, minutes, hours;
    const SHORT* precedingDays;

    // The epoch begins on a Monday. Weekdays are numbered from Sunday.
    TimeFields->Weekday = (SHORT)((days + 1) % 7);
    years = RtlpElapsedDaysToYears(days);
    days -= DaysInYears(years);
    // The epoch follows a 400-year cycle boundary.
    precedingDays = IsLeapYear(years + 1) ? LeapYearDaysPrecedingMonth : NormalYearDaysPrecedingMonth;
    for (month = 1; month <= 12; month++) {
        if (days < (USHORT)precedingDays[month]) {
            days = days - precedingDays[month - 1] + 1;
            break;
        }
    }
    assert(month <= 12);
    assert(days >= 1 && days <= 31);

    seconds = milliseconds / 1000;
    milliseconds %= 1000;
    minutes = seconds / 60;
    seconds %= 60;
    hours = minutes / 60;
    minutes %= 60;

    TimeFields->Year = (SHORT)(years + EPOCH_YEAR);
    TimeFields->Month = (SHORT)month;
    TimeFields->Day = (SHORT)days;
    TimeFields->Hour = (SHORT)hours;
    TimeFields->Minute = (SHORT)minutes;
    TimeFields->Second = (SHORT)seconds;
    TimeFields->Milliseconds = (SHORT)milliseconds;
}

BOOLEAN RtlTimeFieldsToTime(PTIME_FIELDS TimeFields, PLARGE_INTEGER Time) {
    ULONG month = TimeFields->Month - 1;
    ULONG day = TimeFields->Day - 1;
    ULONG year = TimeFields->Year;
    ULONG hour = TimeFields->Hour;
    ULONG minute = TimeFields->Minute;
    ULONG second = TimeFields->Second;
    ULONG milliseconds = TimeFields->Milliseconds;
    ULONG days;

    if (TimeFields->Month < 1 || TimeFields->Day < 1 || year < EPOCH_YEAR || month > 11
        || (SHORT)day >= (IsLeapYear(year) ? DaysInMonth(LeapYearDaysPrecedingMonth, month) :
                                             DaysInMonth(NormalYearDaysPrecedingMonth, month))
        || hour > 23 || minute > 59 || second > 59 || milliseconds > 999) {
        return FALSE;
    }

    days = DaysInYears(year - EPOCH_YEAR);
    if (IsLeapYear(year - (EPOCH_YEAR - 1))) {
        days += LeapYearDaysPrecedingMonth[month];
    } else {
        days += NormalYearDaysPrecedingMonth[month];
    }
    days += day;
    milliseconds += ((hour * 60 + minute) * 60 + second) * 1000;
    Time->QuadPart = ((LONGLONG)days * MILLISECONDS_PER_DAY + milliseconds) * TICKS_PER_MILLISECOND;
    return TRUE;
}
