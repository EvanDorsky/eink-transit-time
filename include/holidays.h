#pragma once
// Holidays: days when commute mode stays off, whatever the commute window says,
// so the panel shows the normal arrivals screen. Fixed-date holidays only, as
// {month 1-12, day}. Add a line to add a day.
#include <time.h>

struct Holiday {
  int month;  // 1-12
  int day;    // 1-31
  const char *name;
};

static const Holiday COMMUTE_HOLIDAYS[] = {
    {12, 25, "Christmas Day"},
    {1, 1, "New Year's Day"},
};

// Whether `lt` (local time) falls on one of COMMUTE_HOLIDAYS.
inline bool isCommuteHoliday(const struct tm &lt) {
  for (const Holiday &h : COMMUTE_HOLIDAYS) {
    if (lt.tm_mon + 1 == h.month && lt.tm_mday == h.day) return true;
  }
  return false;
}
