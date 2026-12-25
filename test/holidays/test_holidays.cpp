// Host test: g++ -std=c++17 -I include test/holidays/test_holidays.cpp -o /tmp/th && /tmp/th
#include <cassert>
#include <cstdio>
#include "holidays.h"

static struct tm day(int month, int mday) {
  struct tm t = {};
  t.tm_mon = month - 1;
  t.tm_mday = mday;
  return t;
}

int main() {
  assert(isCommuteHoliday(day(12, 25)));  // Christmas Day
  assert(isCommuteHoliday(day(1, 1)));    // New Year's Day
  assert(!isCommuteHoliday(day(12, 24)));
  assert(!isCommuteHoliday(day(12, 26)));
  assert(!isCommuteHoliday(day(1, 2)));
  assert(!isCommuteHoliday(day(7, 4)));   // only the listed days
  puts("holidays: ok");
  return 0;
}
